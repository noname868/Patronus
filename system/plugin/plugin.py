# add icmp thread
# 走网络协议栈的，pydivert 版本, 要和client_hello.py还有socket_send_pkt.py配合使用

import socket
import time
import pydivert
from scapy.all import Ether, IP, TCP, Raw, hexdump, sendp, send, sniff, ICMP
from Crypto.Cipher import AES
from Crypto.Util.Padding import pad, unpad
import binascii
import struct
from threading import Thread

PLC_IP   = "192.168.30.222"
PLC_PORT = 102

FPGA_MAC = "60:08:10:94:71:78"
FPGA_IP  = "192.168.16.5"

FACK_HOST_IP = "192.168.204.9"

SRC_MAC  = "20:7b:d2:f0:6b:13"
SRC_IP   = "192.168.202.9"
SRC_PORT = 102

key_hex  = "1111111111111111111111111111111111111111111111111111111111111111"
AES_KEY  = binascii.unhexlify(key_hex)
BLOCK_SIZE = 16

raw_host_port = None

AES_CIPHER = AES.new(AES_KEY, AES.MODE_ECB)

def encrypt_and_forward(packet):
    global raw_host_port 
    scapy_pkt = IP(bytes(packet.raw))
    if not scapy_pkt.haslayer(IP) or not scapy_pkt.haslayer(TCP):
        return

    if not (scapy_pkt[IP].dst == PLC_IP and scapy_pkt[TCP].dport == PLC_PORT):
        return

    raw_host_port = scapy_pkt[TCP].sport

    raw_ip = scapy_pkt.copy()
    raw_ip[TCP].sport = SRC_PORT

    del raw_ip[IP].chksum
    del raw_ip[TCP].chksum

    fack_eth = Ether(src=SRC_MAC, dst=FPGA_MAC, type=0x0800) / raw_ip
    fack_frame = bytes(fack_eth)

    ciphertext = AES_CIPHER.encrypt(pad(fack_frame, BLOCK_SIZE))

    # 五元组
    proto_byte = b'\x05'
    five_tuple = struct.pack(
        "!4s4sHHB",
        socket.inet_aton(raw_ip[IP].dst),
        socket.inet_aton(raw_ip[IP].src),
        raw_ip[TCP].dport,
        raw_ip[TCP].sport,
        raw_ip[IP].proto
    ) + b'\x00' * 3

    length_field = struct.pack(">H", len(fack_frame))
    padding = b'\x00' * 11

    final_payload = proto_byte + five_tuple + length_field + padding + ciphertext

    out_pkt = Ether(src=SRC_MAC, dst=FPGA_MAC, type=0x0800) / \
              IP(src=SRC_IP, dst=FPGA_IP, proto=0xa0) / \
              Raw(load=final_payload)

    del out_pkt[IP].chksum

    sendp(out_pkt, iface="wt_plc1", verbose=False)

# ------------------ 解密 & 注入 ------------------
def decrypt_and_inject(packet):
    global raw_host_port
    scapy_pkt = IP(bytes(packet.raw))
    if not scapy_pkt.haslayer(IP) or scapy_pkt[IP].proto != 0xa0:
        return
    if not scapy_pkt.haslayer(Raw):
        return

    payload = scapy_pkt[Raw].load

    try:
        header_len = 30  # 1 + 16 + 2 + 11

        plaintext_len = int.from_bytes(payload[17:19], 'big')
        print(f"[调试] 明文长度={plaintext_len}")

        cipher_len = ((plaintext_len + BLOCK_SIZE - 1) // BLOCK_SIZE) * BLOCK_SIZE
        ciphertext = payload[-cipher_len:]

        if len(ciphertext) % BLOCK_SIZE != 0:
            print("[错误] 密文长度不是16的倍数！")
            return

        decrypted = AES_CIPHER.decrypt(ciphertext)
        plaintext = decrypted[:plaintext_len]

        eth_frame = Ether(plaintext)
        if not eth_frame.haslayer(IP) or not eth_frame.haslayer(TCP):
            print("[警告] 解出的帧不是 IP/TCP")
            return

        print(f"[解密] 成功还原原始报文")

        eth_frame[TCP].dport = raw_host_port
        del eth_frame[IP].chksum
        del eth_frame[TCP].chksum

        send(eth_frame[IP], verbose=False)
        print("[成功] 注入帧")

    except Exception as e:
        print("[解密错误]", e)



def icmp_req_forward(packet):
    scapy_pkt = IP(bytes(packet.raw))
    if not scapy_pkt.haslayer(IP) or not scapy_pkt.haslayer("ICMP"):
        return
    if scapy_pkt[IP].dst != PLC_IP:  
        return
    icmp_layer = scapy_pkt["ICMP"]
    if icmp_layer.type != 8: 
        return

    scapy_pkt[IP].dst = FPGA_IP

    del scapy_pkt[IP].chksum
    del scapy_pkt["ICMP"].chksum

    eth_frame = Ether(src=SRC_MAC, dst=FPGA_MAC, type=0x0800) / scapy_pkt[IP]

    sendp(eth_frame, iface="wt_plc1", verbose=False)

def icmp_rep_inject(packet):
    scapy_pkt = packet[IP]
    if not scapy_pkt.haslayer(IP) or not scapy_pkt.haslayer("ICMP"):
        return
    if scapy_pkt[IP].src != PLC_IP:
        return
    icmp_layer = scapy_pkt["ICMP"]
    if icmp_layer.type != 0:
        return

    scapy_pkt[IP].dst = SRC_IP
    del scapy_pkt[IP].chksum
    del scapy_pkt["ICMP"].chksum
    send(scapy_pkt, verbose=False)

    hexdump(scapy_pkt)


def encrypt_worker():
    flt = f"outbound and tcp.DstPort == {PLC_PORT} and ip.DstAddr == {PLC_IP}"
    with pydivert.WinDivert(flt) as w:
        for packet in w:
            encrypt_and_forward(packet)

def decrypt_worker():
    flt = f"inbound and ip.SrcAddr == {PLC_IP} and ip.DstAddr == {FACK_HOST_IP}"
    with pydivert.WinDivert(flt) as w:
        for packet in w:
            decrypt_and_inject(packet)

def icmp_req_worker():
    # 抓取出站ICMP发往PLC的包
    flt = f"outbound and icmp and ip.DstAddr == {PLC_IP}"
    with pydivert.WinDivert(flt) as w:
        for packet in w:
            icmp_req_forward(packet)

def icmp_rep_worker():
    flt = f"inbound and icmp and ip.SrcAddr == {PLC_IP} and ip.DstAddr == {FACK_HOST_IP}"
    filter_str = f"icmp and src host {PLC_IP} and dst host {FACK_HOST_IP}"

    sniff(
        filter=filter_str,
        prn=icmp_rep_inject,  
        store=0,  
        count=0  
    )

def plc_return_port_worker():
    global raw_host_port
    flt = f"inbound and ip.SrcAddr == {PLC_IP} and tcp.SrcPort == {PLC_PORT} and tcp.DstPort == {SRC_PORT}"
    with pydivert.WinDivert(flt) as w:
        for packet in w:
            scapy_pkt = IP(bytes(packet.raw))
            if scapy_pkt.haslayer(Ether) and scapy_pkt[Ether].src == SRC_MAC:
                continue
            if scapy_pkt.haslayer(TCP):
                if raw_host_port is None:
                    continue
                scapy_pkt[TCP].dport = raw_host_port
                del scapy_pkt[IP].chksum
                del scapy_pkt[TCP].chksum
                send(scapy_pkt, verbose=False)

if __name__ == "__main__":
    Thread(target=encrypt_worker, daemon=True).start()
    Thread(target=decrypt_worker, daemon=True).start()
    Thread(target=icmp_req_worker, daemon=True).start()
    Thread(target=icmp_rep_worker, daemon=True).start()
    # Thread(target=plc_return_port_worker, daemon=True).start()

    while True:
        time.sleep(1)
