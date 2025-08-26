#pragma once

#include <rte_ether.h>
#include <rte_ip.h>


#include "hls_utils.hpp"
#include "de_encrypt.hpp"

#include "test_client_hello.hpp"
#include "test_ics_normal.hpp"
#include "test_encry_normal.hpp"
#include "test_encry_test_1.hpp"
#include "test_encry_test_2.hpp"
#include "test_encry_test_3.hpp"
#include "test_encry_test_4.hpp"
#include "test_encry_test_5.hpp"
#include "test_hairpin.hpp"
#include "dpdk_init.hpp"

//hdr len
#define ETH_HDR_LEN 14 
#define IPV4_HDR_LEN 20
#define ETH_IPV4_HDR_LEN (ETH_HDR_LEN + IPV4_HDR_LEN)
#define TCP_HDR_LEN 20

//encry hdr construct 
#define EN_PROTO_TYPE_LEN 1
#define EN_FLOWID_LEN 16
#define MEMORY_KEY_LEN 6
#define MEMORY_COUNTER_LEN 2
#define EN_PLAINTEXT_LEN 2
#define EN_PADDING_LEN 11
#define ENCRY_NORMAL_HDR_LEN (ETH_IPV4_HDR_LEN + EN_PROTO_TYPE_LEN + EN_FLOWID_LEN + EN_PLAINTEXT_LEN + EN_PADDING_LEN)
#define ENCRY_TEST_LEN 59

//timestamp
#define TIMESTAMP_LEN 8
#define FPGA_TIMESTAMP_LEN 32

#define HELLO_TYPE 1
#define ICS_NORMAL_TYPE 2
#define ENCRY_NORMAL_TYPE 3
#define ENCRY_TEST_1_TYPE 4
#define ENCRY_TEST_2_TYPE 5
#define ENCRY_TEST_3_TYPE 6
#define ENCRY_TEST_4_TYPE 7
#define ENCRY_TEST_5_TYPE 8
#define HAIRPIN_TYPE 9
#define ICS_NORMAL_TYPE_WITH_TIMESTAMP 10
#define ENCRY_NORMAL_TYPE_WITH_TIMESTAMP 11

static const uint8_t DAUFLT_MAC[RTE_ETHER_ADDR_LEN] = { 0xf9, 0x2e, 0x25, 0x30, 0x68, 0x1e };


#define DST_MAC(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_DST_MAC : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_DST_MAC : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_DST_MAC : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_DST_MAC : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_DST_MAC : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_DST_MAC : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_DST_MAC : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_DST_MAC : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_DST_MAC : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_DST_MAC : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_DST_MAC : \
   DAUFLT_MAC) 
#define SRC_MAC(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_SRC_MAC : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_SRC_MAC : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_SRC_MAC : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_SRC_MAC : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_SRC_MAC : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_SRC_MAC : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_SRC_MAC : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_SRC_MAC : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_SRC_MAC : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_SRC_MAC : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_SRC_MAC : \
   DAUFLT_MAC) 
#define SRC_IP(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_SRC_IP : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_SRC_IP : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_SRC_IP_WITH_TIMESTAMP : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_SRC_IP : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_SRC_IP : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_SRC_IP : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_SRC_IP : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_SRC_IP : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_SRC_IP : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_SRC_IP : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_SRC_IP : \
    "255.255.255.255")
#define DST_IP(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_DST_IP : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_DST_IP : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_DST_IP : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_DST_IP : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_DST_IP : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_DST_IP : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_DST_IP : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_DST_IP : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_DST_IP : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_DST_IP : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_DST_IP : \
    "255.255.255.255")
#define SRC_PORT(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_SRC_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_SRC_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_SRC_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_SRC_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_SRC_PORT : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_SRC_PORT : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_SRC_PORT : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_SRC_PORT : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_SRC_PORT : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_SRC_PORT : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_SRC_PORT : \
    9)
#define DST_PORT(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_DST_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_DST_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_DST_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_DST_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_DST_PORT : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_DST_PORT : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_DST_PORT : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_DST_PORT : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_DST_PORT : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_DST_PORT : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_DST_PORT : \
    0)
#define NEXT_PROTO(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_NEXT_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_NEXT_PORT : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_NEXT_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_NEXT_PORT : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_NEXT_PORT : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_NEXT_PORT : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_NEXT_PORT : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_NEXT_PORT : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_NEXT_PORT : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_NEXT_PORT : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_NEXT_PORT : \
    0)
#define HDR_LEN(pkt_type) \
  ((pkt_type) == HELLO_TYPE ? HELLO_HDR_LEN : \
   (pkt_type) == ICS_NORMAL_TYPE ? ICS_NORMAL_HDR_LEN : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? ICS_NORMAL_HDR_LEN : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? ENCRY_NORMAL_HDR_LEN : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? ENCRY_NORMAL_LEN_WITH_TIMESTAMP : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? ENCRY_TEST_1_LEN : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? ENCRY_TEST_2_LEN : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? ENCRY_TEST_3_LEN : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? ENCRY_TEST_4_LEN : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? ENCRY_TEST_5_LEN : \
   (pkt_type) == HAIRPIN_TYPE ? HAIRPIN_HDR_LEN : \
    0)
#define NB_RX(pkt_type, lcore_id) \
  ((pkt_type) == HELLO_TYPE ? nb_client_hello_rx[lcore_id] : \
   (pkt_type) == ICS_NORMAL_TYPE ? nb_ics_normal_rx[lcore_id] : \
   (pkt_type) == ICS_NORMAL_TYPE_WITH_TIMESTAMP ? nb_ics_normal_rx[lcore_id] : \
   (pkt_type) == ENCRY_NORMAL_TYPE ? nb_encry_normal_rx[lcore_id] : \
   (pkt_type) == ENCRY_NORMAL_TYPE_WITH_TIMESTAMP ? nb_encry_normal_rx[lcore_id] : \
   (pkt_type) == ENCRY_TEST_1_TYPE ? nb_test1_rx[lcore_id] : \
   (pkt_type) == ENCRY_TEST_2_TYPE ? nb_test2_rx[lcore_id] : \
   (pkt_type) == ENCRY_TEST_3_TYPE ? nb_test3_rx[lcore_id] : \
   (pkt_type) == ENCRY_TEST_4_TYPE ? nb_test4_rx[lcore_id] : \
   (pkt_type) == ENCRY_TEST_5_TYPE ? nb_test5_rx[lcore_id] : \
   (pkt_type) == HAIRPIN_TYPE ? nb_hairpin_rx[lcore_id] : \
    nb_hairpin_rx[lcore_id])

struct header_info {
    struct rte_ether_addr eth_dst;
    struct rte_ether_addr eth_src;
    uint32_t ipv4_dst;
    uint32_t ipv4_src;
    uint16_t port_dst;
    uint16_t port_src;
    uint8_t  next_proto;
    uint16_t pkt_len;
};

struct flow_id {
    uint32_t ipv4_src;
    uint32_t ipv4_dst; 
    uint16_t tcp_port_src;
    uint16_t tcp_port_dst;
    uint8_t  proto_type;
    uint8_t blank[3]; 
};

struct meta_info{
    struct flow_id flow_id;//flow id is 16 byte, form by five tuple
    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t public_key[PUBLIC_KEY_LEN];
    // uint8_t shared_secret[SHARE_KEY_LEN];
    uint8_t permissions[64];

    uint16_t plaintext_len;
    uint16_t ciphertext_len;
    uint16_t padding_len;
    uint8_t plaintext[200];
    uint8_t ciphertext[200]; 
    struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
};

struct pktbuf{
  char buf[1500];
  uint16_t pkt_len;
};

static inline void
fill_ethernet_header(struct rte_ether_hdr *eth_hdr, struct header_info *hdr) {
	struct rte_ether_addr s_addr = hdr->eth_src; 
	struct rte_ether_addr d_addr = hdr->eth_dst;
	eth_hdr->src_addr =s_addr;
	eth_hdr->dst_addr =d_addr;
	eth_hdr->ether_type = rte_cpu_to_be_16(0x0800);
}

static inline void
fill_ipv4_header(struct rte_ipv4_hdr *ipv4_hdr, struct header_info *hdr) {
	ipv4_hdr->version_ihl = (4 << 4) + 5; // 0x45
	ipv4_hdr->type_of_service = 0; // 0x00
	ipv4_hdr->total_length = rte_cpu_to_be_16(hdr->pkt_len - ETH_HDR_LEN); // tcp 20
	ipv4_hdr->packet_id = rte_cpu_to_be_16(1); // set random
	ipv4_hdr->fragment_offset = rte_cpu_to_be_16(0);
	ipv4_hdr->time_to_live = 64;
	ipv4_hdr->next_proto_id = hdr->next_proto; 
	ipv4_hdr->hdr_checksum = rte_cpu_to_be_16(0x0);

  ipv4_hdr->src_addr = rte_cpu_to_be_32(hdr->ipv4_src); 
	ipv4_hdr->dst_addr = rte_cpu_to_be_32(hdr->ipv4_dst);

	ipv4_hdr->hdr_checksum = rte_ipv4_cksum(ipv4_hdr);
}

// static inline void
// fill_udp_header(struct rte_udp_hdr *udp_hdr, struct rte_ipv4_hdr *ipv4_hdr, struct header_info *hdr) {
//     udp_hdr->src_port = rte_cpu_to_be_16(hdr->port_src);
// 	udp_hdr->dst_port = rte_cpu_to_be_16(hdr->port_dst);
// 	udp_hdr->dgram_len = rte_cpu_to_be_16(hdr->pkt_len - ETH_IPV4_HDR_LEN);
//     udp_hdr->dgram_cksum = rte_cpu_to_be_16(0x0);
	
// 	udp_hdr->dgram_cksum = rte_ipv4_udptcp_cksum(ipv4_hdr, udp_hdr);
// }

// static inline void
// fill_tcp_header(struct rte_tcp_hdr *tcp_hdr, struct rte_ipv4_hdr *ipv4_hdr, struct header_info *hdr) {
// 	tcp_hdr->src_port = rte_cpu_to_be_16(hdr->port_src);
// 	tcp_hdr->dst_port = rte_cpu_to_be_16(hdr->port_dst);
// 	tcp_hdr->sent_seq = rte_cpu_to_be_32(0);
// 	tcp_hdr->recv_ack = rte_cpu_to_be_32(0);
// 	tcp_hdr->data_off = 0x50;
// 	tcp_hdr->tcp_flags = 2;
// 	tcp_hdr->rx_win = rte_cpu_to_be_16(32);
// 	tcp_hdr->cksum = rte_cpu_to_be_16(0x0);
// 	tcp_hdr->tcp_urp = rte_cpu_to_be_16(0);

// 	tcp_hdr->cksum = rte_cpu_to_be_16(rte_ipv4_udptcp_cksum(ipv4_hdr, tcp_hdr));
// }
void buf_print(struct rte_mbuf *buf);
void print_hex(uint8_t *input, int length);

void hdr_info_gen(struct header_info *hdr_info, int pkt_type, int payload_len);

void hdrmeta_update(struct header_info *hdr, struct meta_info *meta, int pkt_type, size_t i);

void meta_info_gen(
    struct header_info *hdr_info, 
    struct meta_info *meta, 
    uint8_t *private_key,
    uint8_t *plaintext,
    uint16_t plaintext_len,
    uint8_t *permission
);

int trace_init(net_stream &net_rx);
int trace_send(net_stream &net_rx, struct thread_ctx *thread_ctx);

void simple_test(struct thread_ctx *thread_ctx);

struct rte_mbuf *
copy_pkt(
    struct rte_mempool *mbuf_pool, 
    struct pktbuf *pkts
);