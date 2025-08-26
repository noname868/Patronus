#include <rte_common.h>
#include <rte_log.h>
#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_cycles.h>
#include <rte_lcore.h>
#include <rte_mbuf.h>
#include <rte_prefetch.h>
#include <rte_ether.h>
#include <rte_ip.h>
#include <rte_memcpy.h>

#include "pkt_gen.hpp"

#include "para.hpp"
#include "pkt_test.hpp"
#include "hashtable.hpp"
#include "flowlog.hpp"
#include "../deps/aes/aes.h"

#include "TraceParse.hpp"
#include "hls_utils.hpp"
#include "HlsPktBuf.hpp"

typedef HlsPktBuf<1536> pbuf_t;

/* construct DIY */

//proto id
#define IP_PROTO_UDP       0x11
#define IP_PROTO_TCP       0x06
#define IP_PROTO_ENCRYPT   0xa0

void buf_print(struct rte_mbuf *buf){
    int a;
    printf("packet: \n");
    uint8_t* pkt_p = (uint8_t*)rte_pktmbuf_mtod(buf, void *);
    for(a = 0; a < buf->pkt_len; a++){
        printf("%02x ", pkt_p[a]);
        if(a % 16 == 15){
            // printf("%d-%d", a-15, a);
            printf("\n");
        }
    }
    printf("\n");
}


void print_hex(uint8_t *input, int length){
    for(int i = 0; i<length; i++){
        printf("%02x ", input[i]);
        if(i % 16 == 15){
            printf("\n");
        }
    }
    printf("\n");
}

void hdrmeta_update(
    struct header_info *hdr, 
    struct meta_info *meta,
    int pkt_type,
    size_t i //a temp variable
){
    uint32_t ip_dst;
    inet_pton(AF_INET, DST_IP(pkt_type), &ip_dst);
    ip_dst = ntohl(ip_dst); 
    uint32_t hdr_ip_dst = ip_dst + i;
    uint32_t meta_ip_dst = ip_dst + i;

    hdr->ipv4_dst = hdr_ip_dst;
    meta->flow_id.ipv4_dst = ntohl(meta_ip_dst);
}

void
hdr_info_gen(struct header_info *hdr_info, int pkt_type, int payload_len){
    uint32_t ip_dst, ip_src;
    static struct rte_ether_addr eth_dst;
    static struct rte_ether_addr eth_src;
    memcpy(&eth_dst, DST_MAC(pkt_type), RTE_ETHER_ADDR_LEN);
    memcpy(&eth_src, SRC_MAC(pkt_type), RTE_ETHER_ADDR_LEN);
    inet_pton(AF_INET, DST_IP(pkt_type), &ip_dst); 
    ip_dst = ntohl(ip_dst); 
    inet_pton(AF_INET, SRC_IP(pkt_type), &ip_src); 
    ip_src = ntohl(ip_src);

    hdr_info->eth_dst = eth_dst;
    hdr_info->eth_src = eth_src;
    hdr_info->ipv4_dst = ip_dst;
    hdr_info->ipv4_src = ip_src;
    hdr_info->port_dst = DST_PORT(pkt_type);
    hdr_info->port_src = SRC_PORT(pkt_type);

    hdr_info->next_proto = NEXT_PROTO(pkt_type);
    hdr_info->pkt_len = HDR_LEN(pkt_type) + payload_len;
}

//Q: big or little end?
static inline void
flow_id_gen(struct flow_id *flow_id, struct header_info *hdr) {
    flow_id->ipv4_src = rte_cpu_to_be_32(hdr->ipv4_src); 
	flow_id->ipv4_dst = rte_cpu_to_be_32(hdr->ipv4_dst);

    flow_id->tcp_port_src = rte_cpu_to_be_16(hdr->port_src);
    flow_id->tcp_port_dst = rte_cpu_to_be_16(hdr->port_dst);

	flow_id->proto_type = 0x06;//temp: tcp
    memset(flow_id->blank, 0, 3);
}

void meta_info_gen(
    struct header_info *hdr_info, 
    struct meta_info *meta, 
    uint8_t *private_key,
    uint8_t *plaintext,
    uint16_t plaintext_len,
    uint8_t *permission
){
    flow_id_gen(&meta->flow_id, hdr_info);
    memcpy(meta->private_key, private_key, PRIVATE_KEY_LEN);
    if (public_key_gen(meta->private_key, meta->public_key) != 0) {
        printf("Error generating public key.\n");
    }
    //Q: temp    
    memcpy(meta->permissions, permission, PERMISSION_LEN);
    meta->padding_len = EN_PADDING_LEN;

    memcpy(meta->plaintext, plaintext, plaintext_len);
    meta->plaintext_len = plaintext_len;
}

uint64_t gen_pkt_nb = 0;

struct rte_mbuf *
copy_pkt(
    struct rte_mempool *mbuf_pool, 
    struct pktbuf *pkt
){
    // raw data, need to diff flow
    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);
    
    char *buf = rte_pktmbuf_append(mp, pkt->pkt_len);

    if (unlikely(buf == NULL)) {
        printf("Error: failed to allocate packet buffer.\n");
        rte_pktmbuf_free(mp);
        return NULL;
    }

    mp->data_len = pkt->pkt_len;
    mp->pkt_len = pkt->pkt_len;
    uint16_t curr_ofs = 0;

    memcpy(&buf[curr_ofs], pkt->buf, pkt->pkt_len); 

    return mp;
}

// make total encry pkt 
static inline
struct rte_mbuf *make_encry_pkt(
    struct rte_mempool *mbuf_pool, 
    struct header_info *hdr, 
    struct header_info *ori_hdr,
    struct meta_info *meta
) {

    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);

    uint16_t total_len = ETH_IPV4_HDR_LEN + ENCRY_NORMAL_HDR_LEN + meta->ciphertext_len;
    
    char *buf = rte_pktmbuf_append(mp, total_len);

    // updata header info Q?
    ori_hdr->pkt_len = total_len - ETH_HDR_LEN;
    ori_hdr->next_proto = IP_PROTO_ENCRYPT;

    
    if (unlikely(buf == NULL)) {
        printf("Error: failed to allocate packet buffer.\n");
        rte_pktmbuf_free(mp);
        return NULL;
    }

    mp->data_len = total_len;
    mp->pkt_len = total_len;

    uint16_t curr_ofs = 0;

    struct rte_ether_hdr *ether_h = rte_pktmbuf_mtod_offset(mp, struct rte_ether_hdr *, curr_ofs);
    fill_ethernet_header(ether_h, ori_hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = rte_pktmbuf_mtod_offset(mp, struct rte_ipv4_hdr *, curr_ofs);
    fill_ipv4_header(ipv4_h, ori_hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    // encry normal type
    uint8_t proto_type = 0x05;  
    buf[curr_ofs++] = proto_type;

    // five tuple
    memcpy(&buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // len of plaintext
    memcpy(&buf[curr_ofs], &meta->plaintext_len, sizeof(meta->plaintext_len)); 
    curr_ofs += EN_PLAINTEXT_LEN;

    // padding
    memset(&buf[curr_ofs], 0, meta->padding_len);
    curr_ofs += EN_PADDING_LEN;

    memcpy(&buf[curr_ofs], meta->ciphertext, meta->ciphertext_len);

    return mp;
}

static inline void 
encrypt_pkt(struct meta_info *meta, uint8_t *shared_secret) { 
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, shared_secret); 

    size_t ofs = 0;
    size_t block_size = 16;  

    while (ofs < meta->plaintext_len - block_size) {
        uint8_t block[16] = {0};  
        memcpy(block, meta->plaintext + ofs, block_size);
        AES_ECB_encrypt(&ctx, block);
        memcpy(meta->ciphertext + ofs, block, block_size);
        ofs += block_size;
    }

    uint8_t last_block[16] = {0};  

    size_t last_block_len = meta->plaintext_len - ofs;
    memcpy(last_block, meta->plaintext + ofs, last_block_len);

    AES_ECB_encrypt(&ctx, last_block);

    memcpy(meta->ciphertext + ofs, last_block, block_size);
    meta->ciphertext_len = ((meta->plaintext_len + 15) / 16) * 16;  

}

// static inline struct rte_mbuf *
// construct_encry_pkt(
//     HashTable *ht,
//     struct rte_mempool *mbuf_pool, 
//     struct header_info *ori_hdr, 
//     struct meta_info *ori_meta, 
//     size_t i
// ){
//     struct header_info hdr;
//     struct meta_info meta;
//     hdrmeta_update(ori_hdr, &hdr, ori_meta, &meta, i);
//     uint8_t *shared_secret = hs_key_lookup(ht, (unsigned char*)&meta.flow_id);
//     encrypt_pkt(&meta, shared_secret);
//     return make_encry_pkt(mbuf_pool, &hdr, &meta);
// }



/* read from trace */
int trace_init(net_stream &net_rx){
    TraceParse<64> trf(TRACE_FILE);
    trf.Parse();

    if (!trf.IsReady()) {
        std::cerr << "Error: failed to parse trace file " << TRACE_FILE << std::endl;
        return EXIT_FAILURE;
    } else
        std::cerr << "Info: loaded trace file " << TRACE_FILE << std::endl;

    // Push test packets to DUT
    while (trf.Available()) {
        auto pb = trf.GetNextBeat_32();
        auto data = std::get<0>(pb);
        auto len = std::get<1>(pb);
        auto eop = std::get<2>(pb);
        //auto [data, len, eop] = pb; //c++17
        net_axiu_t pkt_axiu;
        for (int i = 0; i < 64 / 4; i++)
            pkt_axiu.data(AP_BSL(4 * i + 3, 4 * i)) = data[i];
        pkt_axiu.strb = 0xFFFFFFFFFFFFFFFFULL >> (64 - len);
        pkt_axiu.keep = pkt_axiu.strb;
        pkt_axiu.last = eop ? 1 : 0;
        net_rx.write(pkt_axiu);
    }
    
    std::cout << "Info: finish trace file loading" << TRACE_FILE << std::endl;
    return 0;
}


static int 
buf_copy(struct rte_mbuf *buf, pbuf_t &pktbuf){
    size_t pkt_len = pktbuf.GetLength();

    char *buf_data = rte_pktmbuf_append(buf, pkt_len);

    if (unlikely(buf_data == NULL)) {
        std::cerr << "Error: failed to allocate packet buffer." << std::endl;
        rte_pktmbuf_free(buf);
        return -1;
    }

    buf->data_len = pkt_len;
    buf->pkt_len = pkt_len;
    int ofs = 0;
    while(ofs < pkt_len - 64){
        ap_uint<512> data = pktbuf.GetBytesLE<64>(ofs);
        memcpy(rte_pktmbuf_mtod_offset(buf, void *, ofs), &data, 64);
        ofs+=64;
    }
    ap_uint<512> data = pktbuf.GetBytesLE<64>(ofs);
    memcpy(rte_pktmbuf_mtod_offset(buf, void *, ofs), &data, pkt_len - ofs);

    return 0;
}


int trace_send(net_stream &net_rx, struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    int res;
    while(!net_rx.empty()){
        /* in one cycle, send one pkt and stuck until rcv its ack */
        pbuf_t pktbuf;
        pktbuf.DoIngress(net_rx);

        struct rte_mbuf *bufs_tx = rte_pktmbuf_alloc(mbuf_pool);
        res = buf_copy(bufs_tx, pktbuf);
        buf_print(bufs_tx);

        uint16_t nb_pkt = 1;
        const uint16_t nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &bufs_tx, nb_pkt);
        if(nb_tx < nb_pkt){
            rte_pktmbuf_free_bulk(&bufs_tx + nb_tx , nb_pkt - nb_tx);
        }

        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];
        uint16_t nb_rx = 0;
        do{
            nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
        }while(nb_rx == 0);
        printf("rcv %d pkts\n", nb_rx);
        for(int i = 0; i < nb_rx; i++){
            buf_print(bufs_rx[i]);
        }
        rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }
    printf("finish trace send\n");

    return 0;
}

static int 
buf_en_copy(struct rte_mbuf *buf, pbuf_t &pktbuf, uint8_t *shared_secret, struct rte_mempool *mbuf_pool){
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, shared_secret); 
    uint16_t pkt_len = pktbuf.GetLength();
    uint16_t ci_pkt_len = ((pkt_len + 15) / 16) * 16;
    uint16_t hdr_len = ETH_IPV4_HDR_LEN + ENCRY_NORMAL_HDR_LEN;
    uint16_t en_pkt_len = ci_pkt_len + hdr_len;

    struct header_info hdr;//template
    hdr_info_gen(&hdr, HELLO_TYPE, 0);

    buf = rte_pktmbuf_alloc(mbuf_pool);
    char *buf_data = rte_pktmbuf_append(buf, en_pkt_len);

    if (unlikely(buf_data == NULL)) {
        std::cerr << "Error: failed to allocate packet buffer." << std::endl;
        rte_pktmbuf_free(buf);
        return -1;
    }

    buf->data_len = en_pkt_len;
    buf->pkt_len = en_pkt_len;

    uint16_t curr_ofs = 0;
    struct rte_ether_hdr *ether_h = rte_pktmbuf_mtod_offset(buf, struct rte_ether_hdr *, curr_ofs);
    fill_ethernet_header(ether_h, &hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = rte_pktmbuf_mtod_offset(buf, struct rte_ipv4_hdr *, curr_ofs);
    fill_ipv4_header(ipv4_h, &hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    // encry normal type
    uint8_t proto_type = 0x05;  
    buf_data[curr_ofs++] = proto_type;

    // five tuple
    struct flow_id flow_id = {0};//Q: temp
    memcpy(&buf_data[curr_ofs], &flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // len of plaintext
    memcpy(&buf_data[curr_ofs], &pkt_len, 2); 
    curr_ofs += 2;

    // padding
    memset(&buf_data[curr_ofs], 0, EN_PADDING_LEN);
    curr_ofs += EN_PADDING_LEN;

    int ofs = 0;
    while(ofs < pkt_len - 16){
        ap_uint<128> data = pktbuf.GetBytesLE<16>(ofs);
        AES_ECB_encrypt(&ctx, (uint8_t *)&data);
        memcpy(rte_pktmbuf_mtod_offset(buf, void *, ofs + hdr_len), &data, 16);
        ofs+=16;
    }
    ap_uint<16> data = pktbuf(pkt_len - 1, ofs);
    AES_ECB_encrypt(&ctx, (uint8_t *)&data);
    memcpy(rte_pktmbuf_mtod_offset(buf, void *, ofs + hdr_len), &data, 16);

    return 0;
}

int trace_encry_send(net_stream &net_rx, struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];
    uint8_t private_key[32];
    uint8_t *server_public_key;
    uint8_t shared_secret[SHARE_KEY_LEN];
    private_key_gen(0xe88e1f8b9e8b33a2, private_key);

    //client_hello
    /* in one cycle, send one pkt and stuck until rcv its ack */
    pbuf_t pktbuf_ch, pktbuf_en;
    struct rte_mbuf *buf_ch;
    pktbuf_ch.DoIngress(net_rx);

    buf_ch = rte_pktmbuf_alloc(mbuf_pool);
    int res = buf_copy(buf_ch, pktbuf_ch);
    buf_print(buf_ch);

    const uint16_t nb_ch = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &buf_ch, 1);
    if(nb_ch < 1){
        rte_pktmbuf_free(buf_ch);
    }

    struct rte_mbuf *buf_sh[RX_BURST_SIZE];
    uint16_t nb_sh = 0;
    do{
        nb_sh = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], buf_sh, RX_BURST_SIZE);
    }while(nb_sh == 0);
    for(int i = 0; i < nb_sh; i++){
        buf_print(buf_sh[i]);
        rte_pktmbuf_free_bulk(buf_sh, nb_sh);
    }
    server_public_key = rte_pktmbuf_mtod_offset(buf_sh[0], uint8_t *, 52);

    //encry pkt send
    struct rte_mbuf *buf_en;
    int ret = shared_secret_gen(private_key, server_public_key, shared_secret);
    pktbuf_en.DoIngress(net_rx);
    buf_en_copy(buf_en, pktbuf_en, shared_secret, mbuf_pool);

    const uint16_t nb_en = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &buf_en, 1);
    if(nb_en < 1){
        rte_pktmbuf_free(buf_en);
    }
    printf("finish trace send\n");

    return 0;
}

#ifdef PCAP_ENABLE
static int pcap_init(void){
    //open pcap file
    const char *pcap_file = PCAP_FILE(FLOW_NUM);
    char errbuf[PCAP_ERRBUF_SIZE];
    handle = pcap_open_offline(pcap_file, errbuf);
    if (handle == NULL) {
        fprintf(stderr, "Cannot open PCAP file: %s\n", errbuf);
        return 1;
    }
    // // Set the interface to promiscuous mode
    // if (pcap_set_promisc(handle, 1) != 0)
    // {
    //     fprintf(stderr,  "Failed to set promiscuous mode\n");
    //     return 1;
    // }
    return 0;
}
    /* open pcap file */
    if (pcap_init() != 0)
        rte_exit(EXIT_FAILURE, "Cannot correctly open pcap file\n");

    /* close pcap file */
    pcap_close(handle);

// Callback function to process each packet in pcap
void packet_handler(uint8_t *args, const struct pcap_pkthdr *header, const uint8_t *packet)
{
    struct packet_buffer *buffer = (struct packet_buffer *)args;
    uint32_t queue_id = buffer->queue_id;

    // Allocate an mbuf for the packet
    rte_memcpy(rte_pktmbuf_mtod(buffer->mbufs[buffer->count], void *), packet, header->caplen);
    buffer->mbufs[buffer->count]->pkt_len = header->len;
    buffer->mbufs[buffer->count]->data_len = header->caplen;
    buffer->count++;

    // int a;
    // printf("packet %d:\n", buffer->count);
    // // uint8_t* pkt_p = (uint8_t*)rte_pktmbuf_mtod(buffer->mbufs[buffer->count], void *);
    // for(a = 0; a < 78; a++){
    //     printf("%02x ", packet[a]);
    //     if(a % 16 == 15){
    //         printf("yes");
    //         printf("\n");
    //     }
    // }
    // printf("\n");
}

    for (i = 0; i < lconf->n_rx_queue; i++){
        queue_id = lconf->rx_queue_list[i];
        pkt_buffer[queue_id].mbufs = (struct rte_mbuf **) malloc(sizeof(struct rte_mbuf *) * PKTS_NUM);
        //initialize pkt_buffers
        
        int num_allocated = rte_pktmbuf_alloc_bulk(pktmbuf_pool[queue_id], 
                               pkt_buffer[queue_id].mbufs, PKTS_NUM);
        pkt_buffer[queue_id].count = 0;
        pkt_buffer[queue_id].lcore_id = lcore_id;
        pkt_buffer[queue_id].queue_id = queue_id;
        if(pcap_loop(handle, -1, packet_handler, (u_char *)&pkt_buffer[queue_id]) != 0){
            rte_exit(EXIT_FAILURE, "Error in pcap_loop: %s\n", pcap_geterr(handle));
        }
    }
#endif