// make tcp pkt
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

#include <unistd.h>

// #include "test_ics_normal.hpp"
#include "test_encry_normal.hpp"


#include "pkt_test.hpp"
#include "hashtable.hpp"
#include "pkt_gen.hpp"
#include "flowlog.hpp"


static inline struct rte_mbuf *
make_tcp_pkt(
    struct rte_mempool *mbuf_pool, 
    struct header_info *hdr,
    struct meta_info *meta
) {

    // raw data, need to diff flow
    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);

    // length of client hello  pkt
    uint16_t pkt_len = hdr->pkt_len;

printf("pkt len is %d\n", pkt_len);

    char *buf = rte_pktmbuf_append(mp, hdr->pkt_len);

    if (unlikely(buf == NULL)) {
        printf("Error: failed to allocate packet buffer.\n");
        rte_pktmbuf_free(mp);
        return NULL;
    }

    mp->data_len = pkt_len;
    mp->pkt_len = pkt_len;

    uint16_t curr_ofs = 0;

    // thernet header
    struct rte_ether_hdr *ether_h = rte_pktmbuf_mtod_offset(mp, struct rte_ether_hdr *, curr_ofs);
    fill_ethernet_header(ether_h, hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = rte_pktmbuf_mtod_offset(mp, struct rte_ipv4_hdr *, curr_ofs);
    fill_ipv4_header(ipv4_h, hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    // payload
    memcpy(&buf[curr_ofs], meta->plaintext + ETH_IPV4_HDR_LEN, meta->plaintext_len - ETH_IPV4_HDR_LEN);


//     #ifdef RTT_VERSION
//     // tcp protocal
//     memcpy(&buf[curr_ofs], meta->plaintext + ETH_IPV4_HDR_LEN, TCP_HDR_LEN);
//     curr_ofs += TCP_HDR_LEN;

//     // timestamp
//     memset(&buf[curr_ofs], 0, 40);
//     curr_ofs += 40;

//     // payload
// printf("raw data\n");
// print_hex(meta->plaintext, meta->plaintext_len);
//     memcpy(&buf[curr_ofs], meta->plaintext + ETH_IPV4_HDR_LEN + TCP_HDR_LEN, meta->plaintext_len - ETH_IPV4_HDR_LEN - TCP_HDR_LEN - 40);
//     #endif

    return mp;
}

// get ciphertext ffom plaintext
static inline
void make_ciphertext(
    HashTable *ht,
    struct meta_info *meta,
    uint8_t *private_key
){
    // shared key to get ciphertext
    private_key_gen(0xe88e1f8b9e8b33a2, private_key);
// print_hex(private_key, 32);
    uint8_t *shared_secret = hs_key_lookup(ht, (unsigned char*)&meta->flow_id, SHARED_KEY);
printf("when make tcp pkt, the is share_secret is\n");
print_hex(shared_secret, 32);
    encrypt_pkt(meta->plaintext, meta->plaintext_len, meta->ciphertext, shared_secret);
    meta->ciphertext_len = ((meta->plaintext_len + 15)/16)*16;
    // encrypt_pkt(&in_meta, shared_secret);
}

// make total encry pkt 
static inline
struct rte_mbuf *make_encry_pkt(
    struct rte_mempool *mbuf_pool,  
    struct header_info *en_hdr,
    struct meta_info *in_meta
) {
// printf("test0\n");
    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);
if (mp == NULL) {
        printf("mp == NUll\n");
}

    uint16_t pkt_len = en_hdr->pkt_len;
// printf("pkt len is %d\n", pkt_len);
// printf("test0:0\n");  

if (pkt_len > rte_pktmbuf_tailroom(mp)) {

    printf("room is not enough\n");
}
    char *buf = rte_pktmbuf_append(mp, pkt_len);
// printf("test0:0：0：0\n");
    if (unlikely(buf == NULL)) {
        printf("Error: failed to allocate packet buffer.\n");
        rte_pktmbuf_free(mp);
        return NULL;
    }
// printf("test0:0：0\n");
    mp->data_len = pkt_len;
    mp->pkt_len = pkt_len;

    uint16_t curr_ofs = 0;
// printf("test1\n");
    // ether header
    struct rte_ether_hdr *ether_h = rte_pktmbuf_mtod_offset(mp, struct rte_ether_hdr *, curr_ofs);
    fill_ethernet_header(ether_h, en_hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = rte_pktmbuf_mtod_offset(mp, struct rte_ipv4_hdr *, curr_ofs);
    fill_ipv4_header(ipv4_h, en_hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);
// printf("test2\n");
    // encry normal type
    
    

    #ifdef THROUGHPUT_VERSION
    uint8_t proto_type = 0x05;  
    buf[curr_ofs++] = proto_type;
    #endif

    #ifdef RTT_VERSION
    uint8_t proto_type = 0x22;  
    buf[curr_ofs++] = proto_type;
    #endif

    // five tuple
    memcpy(&buf[curr_ofs], &in_meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // len of plaintext
    // big_endian
    uint16_t temp_plaintext_len = rte_cpu_to_be_16(in_meta->plaintext_len);
    memcpy(&buf[curr_ofs], &temp_plaintext_len, sizeof(temp_plaintext_len)); 
    curr_ofs += EN_PLAINTEXT_LEN;
// printf("test3\n");

    #ifdef THROUGHPUT_VERSION
    // padding
    memset(&buf[curr_ofs], 0, in_meta->padding_len);
    curr_ofs += EN_PADDING_LEN;
    #endif

    #ifdef RTT_VERSION
    // padding
    memset(&buf[curr_ofs], 0, TIMESTAMP_LEN + FPGA_TIMESTAMP_LEN + BLANK_LEN);
    curr_ofs += TIMESTAMP_LEN + FPGA_TIMESTAMP_LEN + BLANK_LEN;
    #endif
    


// printf("test4\n");
    memcpy(&buf[curr_ofs], in_meta->ciphertext, in_meta->ciphertext_len);
// printf("test5\n");

    return mp;
}


int encry_normal_test(struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    HashTable ht;
    initHashTable(&ht);

    struct header_info in_hdr; // ics normal
    struct meta_info in_meta;// ics normal
    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[85] = {0xFC, 0x76, 0x92, 0x00, 0x12, 0x29, 0x08, 0xC0, 0xEB, 0xDE, 0x3D, 0x7E, 0x08, 0x00, 0x45, 0x00, 0x00, 0x47, 0x12, 0x34, 0x00, 0x00, 0x80, 0x06, 0x00, 0x00, 0xC0, 0xA8, 0x00, 0x21, 0x1E, 0x00, 0x00, 0x01, 0xC3, 0x50, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x02, 0x20, 0x00, 0x21, 0x59, 0x00, 0x00, 0x03, 0x00, 0x00, 0x1F, 0x02, 0xF0, 0x80, 0x32, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x04, 0x01, 0x12, 0x0A, 0x10, 0x02, 0x00, 0x03, 0x00, 0x00, 0x82, 0x00, 0x00, 0x26};;//placeholder

    //                                                                                                                                                                                                                                                                                                          0x013280F0021F00000300005921002002500000000000000000660050C30100000A0100001EAF520640000001004700004500087E3DDEEBC0082912009276FC

    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
    struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

    // pliantext of diff flow 
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 85 - ETH_IPV4_HDR_LEN); // temp
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 85, permission);
    hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, 1); // just one, pkt_count/NUM

    bufs_tx[0] = make_tcp_pkt(mbuf_pool, &in_hdr, &in_meta);
    memcpy(in_meta.plaintext, rte_pktmbuf_mtod(bufs_tx[0], uint8_t *), in_meta.plaintext_len);

print_hex(in_meta.plaintext, in_meta.plaintext_len);
    
    // make ciphertext
    make_ciphertext(&ht, &in_meta, private_key);

print_hex(in_meta.ciphertext, in_meta.ciphertext_len);

    struct header_info en_hdr; // encry normal

    hdr_info_gen(&en_hdr, ENCRY_NORMAL_TYPE, ENCRY_NORMAL_HDR_LEN + in_meta.ciphertext_len -ETH_IPV4_HDR_LEN); 
    bufs_tx[0] = make_encry_pkt(mbuf_pool, &en_hdr, &in_meta);

    printf("start encry normal test\n");
        
    printf("rx pkt is:\n");

    // rcv encry normal ack pkt and process
    uint16_t nb_rx = 0;
    do{
        nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
    }while(nb_rx == 0);
    printf("rcv %d ics normal ack pkt\n", nb_rx);

    for(int i = 0; i < nb_rx; i++){
        print_hex(rte_pktmbuf_mtod_offset(bufs_rx[i], uint8_t *, 0), 256); 
    } 

    

    // send encry normal pkt and process
    uint16_t nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], bufs_tx, 1);
    if (nb_tx != 1){
        printf("send ics normal pkt failed\n"); 
        rte_pktmbuf_free(bufs_tx[0]);
        return -1;
    }
    printf("send ics normal pkt successful\n");

    return 0;

}

int hello_encry_normal_single_test(struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    HashTable ht;
    initHashTable(&ht);

    struct header_info ch_hdr; //client hello
    struct header_info in_hdr; //ics normal pkt
    struct meta_info in_meta;  //client hello meta from ics 


    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[85] = {0xFC, 0x76, 0x92, 0x00, 0x12, 0x29, 0x08, 0xC0, 0xEB, 0xDE, 0x3D, 0x7E, 0x08, 0x00, 0x45, 0x00, 0x00, 0x47, 0x12, 0x34, 0x00, 0x00, 0x80, 0x06, 0x00, 0x00, 0xC0, 0xA8, 0x00, 0x21, 0x1E, 0x00, 0x00, 0x01, 0xC3, 0x50, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x02, 0x20, 0x00, 0x21, 0x59, 0x00, 0x00, 0x03, 0x00, 0x00, 0x1F, 0x02, 0xF0, 0x80, 0x32, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x04, 0x01, 0x12, 0x0A, 0x10, 0x02, 0x00, 0x03, 0x00, 0x00, 0x82, 0x00, 0x00, 0x26};;//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    private_key_gen(0xe88e1f8b9e8b33a2, private_key);
    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 85 - ETH_IPV4_HDR_LEN);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 85, permission);

    printf("start sent client hello pkt of diff flow to set up communication.\n");
    for(int i = 0; i < 2; i++){
        hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, 6);
        one_link_start(&ht, &ch_hdr, &in_meta, thread_ctx);

printf("in hs insert value look up is\n");
print_hex(hs_key_lookup(&ht, (unsigned char*)&in_meta.flow_id, SHARED_KEY), 32);
    }

    struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
    struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

    hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, 6); // just one, pkt_count/NUM
            bufs_tx[0] = make_tcp_pkt(mbuf_pool, &in_hdr, &in_meta);
            memcpy(in_meta.plaintext, rte_pktmbuf_mtod(bufs_tx[0], uint8_t *), in_meta.plaintext_len);
printf("plaintext in diff flow\n");
print_hex(in_meta.plaintext, in_meta.plaintext_len);
    
            // make ciphertext
            make_ciphertext(&ht, &in_meta, private_key);
printf("ciphertext in diff flow\n");
print_hex(in_meta.ciphertext, in_meta.ciphertext_len);
            struct header_info en_hdr; // encry normal

            
            #ifdef THROUGHPUT_VERSION
            hdr_info_gen(&en_hdr, ENCRY_NORMAL_TYPE, in_meta.ciphertext_len); 
            #endif

            #ifdef RTT_VERSION
            hdr_info_gen(&en_hdr, ENCRY_NORMAL_TYPE, ENCRY_NORMAL_LEN_WITH_TIMESTAMP - ENCRY_NORMAL_HDR_LEN); 
            #endif

            bufs_tx[0] = make_encry_pkt(mbuf_pool, &en_hdr, &in_meta);
printf("sned what in diff flow\n");
buf_print(bufs_tx[0]);

int nb_tx;

    while(force_quit == 0);
    {
        nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], bufs_tx, 1);
        printf("test1");
    }
     
    if (nb_tx < 1){
        rte_pktmbuf_free(bufs_tx[0]);
    }

    uint16_t nb_rx = 0;
    do{
        nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
    }while(nb_rx == 0);
    if(nb_rx){
        rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }

    return 0;
}

#ifndef ENCRY_TEST_6
int inline encry_normal_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    if(likely((rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0x06) 
               )){ 
        uint32_t id = thread_ctx->lcore_id;

        rtt[id][nb_encry_normal_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 54));

        // int ofs = 8;
        // for (int i = 0; i < 8; i++)
        // {
        //     stage_time[id][i][nb_encry_normal_rx[id]] = rte_cpu_to_be_32(*rte_pktmbuf_mtod_offset(pkt_buf, uint32_t *, 54 + ofs));
        //     ofs += 4;
        // }

        nb_encry_normal_rx[id]++;

        return 1;
    }
    return 0;
}
#endif

#ifdef ENCRY_TEST_6
int inline encry_normal_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    if(likely((rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0xa0) 
               )){ 
        uint32_t id = thread_ctx->lcore_id;

        rtt[id][nb_encry_normal_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 98));

        // int ofs = 8;
        // for (int i = 0; i < 8; i++)
        // {
        //     stage_time[id][i][nb_encry_normal_rx[id]] = rte_cpu_to_be_32(*rte_pktmbuf_mtod_offset(pkt_buf, uint32_t *, 54 + ofs));
        //     ofs += 4;
        // }

        nb_encry_normal_rx[id]++;

        return 1;
    }
    return 0;
}
#endif


#ifdef RTT_VERSION
int hello_encry_normal_rxtx(
    struct header_info *hdr,
    struct meta_info *meta,
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    uint64_t record_count = 0;
    uint64_t pkt_count = 0;

#ifdef FLOWLOG_ENABLE
    uint64_t start_time;
    struct flow_sta sta;
    memset(&sta, 0, sizeof(struct flow_sta));
    sta.time_last_print = start_time = rte_rdtsc();
#endif

    printf("start encry normal test in core %d\n", rte_lcore_id());

    uint64_t ts_now;

    while(!force_quit && record_count < MAX_RECORD_COUNT){
        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);
        if(sta.total_tx == sta.total_rx){
            uint64_t *ts_p = rte_pktmbuf_mtod_offset(meta->bufs_tx[0], uint64_t *, ETH_IPV4_HDR_LEN + EN_PROTO_TYPE_LEN + EN_FLOWID_LEN + EN_PLAINTEXT_LEN);
            ts_now = rte_rdtsc();
            *ts_p = rte_cpu_to_be_64(ts_now);

            const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &meta->bufs_tx[0], 1);
            sta.total_tx += nb_tx;
            sta.total_txB += meta->bufs_tx[0]->pkt_len * nb_tx;
        }
        
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
        ts_now = rte_rdtsc();

        for(int i = 0; i < nb_rx; i++){
            sta.total_rx += encry_normal_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;  
        }
        // rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ENCRY_NORMAL_TYPE);
#endif

    return 0;
}

#endif



#ifdef THROUGHPUT_VERSION

#define TARGET_GAP         32      // 期望维持的收发差值
#define BURST_ADAPT_STEP   8       // 突发量调整步长
#define TX_DRAIN_US        100     // 发送队列排空检测周期

int hello_encry_normal_rxtx(
    struct header_info *hdr,
    struct meta_info *meta,
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    uint64_t record_count = 0;
    uint16_t tx_burst = TX_BURST_SIZE; // 动态突发大小

#ifdef FLOWLOG_ENABLE
    uint64_t start_time;
    struct flow_sta sta;
    memset(&sta, 0, sizeof(struct flow_sta));
    sta.time_last_print = start_time = rte_rdtsc();
#endif

struct rte_mbuf *bufs_rx[RX_BURST_SIZE];
struct rte_mbuf *bufs_tx[TX_BURST_SIZE];

    uint64_t prev_tsc = rte_rdtsc();
    const uint64_t drain_tsc = (rte_get_tsc_hz() + US_PER_S - 1) / US_PER_S * TX_DRAIN_US;

    while(!force_quit && record_count < MAX_RECORD_COUNT) {
        uint64_t diff_tsc, cur_tsc;
        
        /* 1. 优先收包处理 */
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], 
                         bufs_rx, RX_BURST_SIZE);
        if (nb_rx > 0) {
            // 实时吞吐量计算
            sta.total_rx += nb_rx;
            sta.total_rxB += nb_rx * bufs_rx[0]->pkt_len;
            rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        }

        /* 2. 智能发送控制 */
        cur_tsc = rte_rdtsc();
        diff_tsc = cur_tsc - prev_tsc;
        
        // // 发送队列排空检测
        // if (unlikely(diff_tsc > drain_tsc)) { 
        //     int tx_inflight = rte_eth_rx_queue_count(lconf->port, lconf->tx_queue_list[0]);

        //     if(tx_inflight == 0) break;
            
        //     // 动态调整突发大小
        //     if (tx_inflight > (tx_burst * 2)) {
        //         tx_burst = RTE_MAX(tx_burst - BURST_ADAPT_STEP, BURST_ADAPT_STEP);
        //     } else if (tx_inflight < tx_burst) {
        //         tx_burst = RTE_MIN(tx_burst + BURST_ADAPT_STEP, TX_BURST_SIZE);
        //     }
        //     prev_tsc = cur_tsc;
        // }

        // 基于接收速率的发送控制
        int current_gap = sta.total_tx - sta.total_rx;
        if (current_gap < TARGET_GAP) {
            const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], meta->bufs_tx, TX_BURST_SIZE);
            sta.total_tx += nb_tx;
            sta.total_txB += meta->bufs_tx[0]->pkt_len * nb_tx;

        }

        /* 3. 精确休眠控制 */
        if (nb_rx == 0 && current_gap >= TARGET_GAP) {
            rte_pause(); // 轻量级CPU等待指令
        }

        if(sta.total_tx > 4000) break;
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ICS_NORMAL_TYPE);
#endif
    return 0;

}

#endif


int hello_encry_normal_test(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr;//client hello
    struct meta_info ch_meta;//client hello
    struct header_info in_hdr;//ics normal
    struct meta_info in_meta;//ics normal

    uint8_t private_key[PRIVATE_KEY_LEN];
    #ifdef THROUGHPUT_VERSION
    uint8_t plaintext[85] = {0xFC, 0x76, 0x92, 0x00, 0x12, 0x29, 0x08, 0xC0, 0xEB, 0xDE, 0x3D, 0x7E, 0x08, 0x00, 0x45, 0x00, 0x00, 0x47, 0x12, 0x34, 0x00, 0x00, 0x80, 0x06, 0x00, 0x00, 0xC0, 0xA8, 0x00, 0x21, 0x1E, 0x00, 0x00, 0x01, 0xC3, 0x50, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x02, 0x20, 0x00, 0x21, 0x59, 0x00, 0x00, 0x03, 0x00, 0x00, 0x1F, 0x02, 0xF0, 0x80, 0x32, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x04, 0x01, 0x12, 0x0A, 0x10, 0x02, 0x00, 0x03, 0x00, 0x00, 0x82, 0x00, 0x00, 0x26};;//placeholder
    #endif

    #ifdef RTT_VERSION

    #ifndef ENCRY_TEST_6
    uint8_t plaintext[125] = {0xFC, 0x76, 0x92, 0x00, 0x12, 0x29, 0x08, 0xC0, 0xEB, 0xDE, 0x3D, 0x7E, 0x08, 0x00, 0x45, 0x00, 0x00, 0x47, 0x12, 0x34, 0x00, 0x00, 0x80, 0x06, 0x00, 0x00, 0xC0, 0xA8, 0x00, 0x21, 0x1E, 0x00, 0x00, 0x01, 0xC3, 0x50, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x02, 0x20, 0x00, 0x21, 0x59, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x1F, 0x02, 0xF0, 0x80, 0x32, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x04, 0x01, 0x12, 0x0A, 0x10, 0x02, 0x00, 0x03, 0x00, 0x00, 0x82, 0x00, 0x00, 0x26};;//placeholder
    #endif

    #ifdef ENCRY_TEST_6
    uint8_t plaintext[PAYLOAD_LEN] = {0};
    plaintext[34] = {0xc3};
    plaintext[35] = {0x50};
    plaintext[36] = {0x00};
    plaintext[37] = {0x66};
    #endif

    #endif

    uint8_t permission[PERMISSION_LEN] = {0};//placeholder
    for(int i = 0; i < PERMISSION_LEN; i++){
        permission[i] = 0xFF;
    }
    private_key_gen(0xe88e1f8b9e8b33a2, private_key);

    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);

    #ifdef THROUGHPUT_VERSION
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 85 - ETH_IPV4_HDR_LEN);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 85, permission);
    #endif

    #ifdef RTT_VERSION

    #ifndef ENCRY_TEST_6
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 85 + 40 - ETH_IPV4_HDR_LEN);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 85 + 40, permission);
    #endif

    #ifdef ENCRY_TEST_6
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, PAYLOAD_LEN - ETH_IPV4_HDR_LEN);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, PAYLOAD_LEN, permission);
    #endif
    #endif

    all_link_start(&ch_hdr, &in_hdr, &in_meta, thread_ctx, ICS_NORMAL_TYPE);

    int pkt_count = 0;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    for(int i = 0; i < TX_BURST_SIZE; i++){
        // hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, pkt_count%FLOW_NUM); // just one, pkt_count/NUM    
        in_meta.bufs_tx[i] = make_tcp_pkt(mbuf_pool, &in_hdr, &in_meta);
        memcpy(in_meta.plaintext, rte_pktmbuf_mtod(in_meta.bufs_tx[i], uint8_t *), in_meta.plaintext_len);

        uint8_t *private_key = hs_key_lookup(thread_ctx->flow_ht, (unsigned char*)&in_meta.flow_id, PRIVATE_KEY);
        make_ciphertext(thread_ctx->flow_ht, &in_meta, private_key);

        struct header_info en_hdr; // encry normal
        hdr_info_gen(&en_hdr, ENCRY_NORMAL_TYPE_WITH_TIMESTAMP, in_meta.ciphertext_len); 

        in_meta.bufs_tx[i] = make_encry_pkt(mbuf_pool, &en_hdr, &in_meta);

        buf_print(in_meta.bufs_tx[0]);
    }
    buf_print(in_meta.bufs_tx[0]);
printf("vid is %d\n", thread_ctx->lconf->vid);
    if(thread_ctx->lconf->lcore_type == RXTX_CORE){

buf_print(in_meta.bufs_tx[0]);
        hello_encry_normal_rxtx(&in_hdr, &in_meta, thread_ctx);
    }
    return 0;
}