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

#include "test_encry_test_2.hpp"


#include "pkt_test.hpp"
#include "hashtable.hpp"
#include "pkt_gen.hpp"
#include "flowlog.hpp"


// make encry test2 pkt
static inline struct rte_mbuf *
make_encry_test2_pkt(
    struct rte_mempool *mbuf_pool, 
    struct header_info *hdr,
    struct meta_info *meta
) {

    // raw data, need to diff flow
    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);

    uint16_t pkt_len = hdr->pkt_len;

    char *buf = rte_pktmbuf_append(mp, hdr->pkt_len);

    if (unlikely(buf == NULL)) {
        printf("Error: failed to allocate packet buffer.\n");
        rte_pktmbuf_free(mp);
        return NULL;
    }

    mp->data_len =  pkt_len;
    mp->pkt_len =  pkt_len;

    uint16_t curr_ofs = 0;

    // thernet header
    struct rte_ether_hdr *ether_h = rte_pktmbuf_mtod_offset(mp, struct rte_ether_hdr *, curr_ofs);
    fill_ethernet_header(ether_h, hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = rte_pktmbuf_mtod_offset(mp, struct rte_ipv4_hdr *, curr_ofs);
    fill_ipv4_header(ipv4_h, hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    // proto type
    uint8_t proto_type = 0x11;  // type of encry test2
    buf[curr_ofs++] = proto_type;

    // flow id
    memcpy(&buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += EN_FLOWID_LEN;

    // memory id
    uint8_t memory_key[MEMORY_KEY_LEN] = {0x00, 0x00, 0x82, 0x00, 0x00, 0x26};
    memcpy(&buf[curr_ofs], memory_key, MEMORY_KEY_LEN); 
    curr_ofs += MEMORY_KEY_LEN;

    // ket count
    int8_t memory_counter[2] = {0};
    memory_counter[1] = 1;
    memcpy(&buf[curr_ofs], memory_counter, MEMORY_COUNTER_LEN); 

    return mp;
}


int encry_test_2_single(struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    HashTable ht;
    initHashTable(&ht);

    struct header_info hdr; 
    struct meta_info meta;  


    uint8_t private_key[PRIVATE_KEY_LEN] = {0};
    uint8_t plaintext[10] = {0};
    uint8_t permission[PERMISSION_LEN] = {0};

    private_key_gen(0xe88e1f8b9e8b33a2, private_key);
    hdr_info_gen(&hdr, ENCRY_TEST_2_TYPE, 0);
    meta_info_gen(&hdr, &meta, private_key, plaintext, 10, permission);
printf("pkt len is %d\n", ENCRY_TEST_2_LEN);
printf("pkt len is %d\n", hdr.pkt_len);


    struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
    struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

    hdrmeta_update(&hdr, &meta, ENCRY_TEST_2_TYPE, 0);
printf("pkt len is %d\n", hdr.pkt_len);
    bufs_tx[0] = make_encry_test2_pkt(mbuf_pool, &hdr, &meta);

printf("send what in encry test2 pkt\n");
buf_print(bufs_tx[0]);

    int nb_tx;

    // while(force_quit == 0); // for test
    // {
        nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], bufs_tx, 1);
     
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

int inline test2_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    if(likely((rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0xa0) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 34) == 0x52))){ 
        uint32_t id = thread_ctx->lcore_id;

        rtt[id][nb_test2_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 98));

        // int ofs = 8;
        // for (int i = 0; i < 8; i++)
        // {
        //     stage_time[id][i][nb_test1_rx[id]] = rte_cpu_to_be_32(*rte_pktmbuf_mtod_offset(pkt_buf, uint32_t *, 53 + ofs));
        //     ofs += 4;
        // }

        nb_test2_rx[id]++;

        return 1;
    }
    return 0;
}



#ifdef RTT_VERSION
int encry_test_2_txrx(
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

    printf("start hairpin test in core %d\n", rte_lcore_id());

    uint64_t ts_now;

    while(!force_quit && record_count < MAX_RECORD_COUNT){
        if(sta.total_tx == sta.total_rx){
            uint64_t *ts_p = rte_pktmbuf_mtod_offset(meta->bufs_tx[0], uint64_t *, ENCRY_TEST_1_LEN);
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
            sta.total_rx += test2_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;  
        }
        // rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ICS_NORMAL_TYPE);
#endif

    return 0;
}

#endif

#ifdef THROUGHPUT_VERSION
int encry_test_2_txrx(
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

    printf("start hairpin test in core %d\n", rte_lcore_id());

    uint64_t ts_now;

    while(!force_quit && record_count < MAX_RECORD_COUNT){
        if(sta.total_tx == sta.total_rx){
            uint64_t *ts_p = rte_pktmbuf_mtod_offset(meta->bufs_tx[0], uint64_t *, ENCRY_TEST_1_LEN);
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
            sta.total_rx += nb_rx;// test2_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;  
        }
        // rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ICS_NORMAL_TYPE);
#endif

    return 0;
}

#endif

int encry_test_2(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct header_info ecy1_hdr; //encrypt test 1 pkt
    struct meta_info in_meta;  //client hello meta from ics 
    struct meta_info ecy1_meta;  //encrypt test 1 pkt

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    unsigned int seed = 0xe88e1f8;
    private_key_gen(rand_r(&seed), private_key);
    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 0);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);


    #ifdef THROUGHPUT_VERSION
    hdr_info_gen(&ecy1_hdr, ENCRY_TEST_2_TYPE, 0);
    #endif

    #ifdef RTT_VERSION
    hdr_info_gen(&ecy1_hdr, ENCRY_TEST_2_TYPE, TIMESTAMP_LEN);
    #endif

    meta_info_gen(&ecy1_hdr, &in_meta, private_key, plaintext, 10, permission);

    int pkt_count = 0;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    for(int i = 0; i < TX_BURST_SIZE; i++){
        // hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, pkt_count%FLOW_NUM); // just one, pkt_count/NUM
        in_meta.bufs_tx[i] = make_encry_test2_pkt(mbuf_pool, &ecy1_hdr, &in_meta);
// printf("send what in ics normal pkt.\n");
// buf_print(in_meta.bufs_tx[i]);
        pkt_count++;
    }

sleep(1);

    // all_link_start(&ch_hdr, &in_hdr, &in_meta, thread_ctx);

    if(thread_ctx->lconf->lcore_type == RXTX_CORE){
        encry_test_2_txrx(&ecy1_hdr, &in_meta, thread_ctx);
    }
    return 0;
}