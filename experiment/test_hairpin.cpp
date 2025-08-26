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

#include <sys/time.h>


#include "test_hairpin.hpp"

#include "pkt_gen.hpp"
#include "pkt_test.hpp"
#include "para.hpp"
#include "flowlog.hpp"

static inline struct rte_mbuf *
make_hairpin_pkt(
    struct rte_mempool *mbuf_pool, 
    struct header_info *hdr, 
    struct meta_info *meta
) {

    struct rte_mbuf *mp = rte_pktmbuf_alloc(mbuf_pool);

    // length of client hello  pkt
    uint16_t pkt_len = hdr->pkt_len;

    char *buf = rte_pktmbuf_append(mp, pkt_len);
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

    //DIY part
    // proto type
    uint8_t proto_type = 0x15;  // type of hairpin pkt
    buf[curr_ofs++] = proto_type;

    // raw_data
    // memcpy(&buf[curr_ofs], raw_data, rawd_len); 

    return mp;
}

uint64_t get_global_time() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (tv.tv_sec * 1000000) + tv.tv_usec;
}

int inline hairpin_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    if(likely((rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0xa0) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 34) == 0x15))){
        uint32_t id = thread_ctx->lcore_id;

        rtt[id][nb_hairpin_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 35));
        nb_hairpin_rx[id]++;

        return 1;
    }
    return 0;
}


#ifdef RTT_VERSION
int hairpin_txrx(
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

        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);
        if(sta.total_tx == sta.total_rx){
            uint64_t *ts_p = rte_pktmbuf_mtod_offset(meta->bufs_tx[0], uint64_t *, HAIRPIN_HDR_LEN);
            ts_now = rte_rdtsc();
            *ts_p = rte_cpu_to_be_64(ts_now);

            const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &meta->bufs_tx[0], 1);

            if(nb_tx){
                sta.total_tx += nb_tx;
                sta.total_txB += meta->bufs_tx[0]->pkt_len * nb_tx;
            }
        }
        
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
        ts_now = rte_rdtsc();

        for(int i = 0; i < nb_rx; i++){
            sta.total_rx += hairpin_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;
        }
        rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
    }
#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HAIRPIN_TYPE);
#endif

    return 0;
}
#endif

#ifdef THROUGHPUT_VERSION
int hairpin_txrx(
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

    while(!force_quit && record_count < MAX_RECORD_COUNT){

        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

        // record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);

        sta.total_rx += nb_rx;
        sta.total_rxB += nb_rx * bufs_rx[0]->pkt_len;
        // rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        
        const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], meta->bufs_tx, TX_BURST_SIZE);
        sta.total_tx += nb_tx;
        sta.total_txB += meta->bufs_tx[0]->pkt_len * nb_tx;
        
    }
#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HAIRPIN_TYPE);
#endif

    return 0;
}

#endif



int hairpin_test(struct thread_ctx *thread_ctx){

    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    struct header_info hdr; 
    struct meta_info meta;
    uint32_t rawd_len = 8;

    uint8_t private_key[PRIVATE_KEY_LEN] = {1};
    uint8_t plaintext[10] = {0};
    uint8_t permission[PERMISSION_LEN] = {0};

    hdr_info_gen(&hdr, HAIRPIN_TYPE, 64 - HAIRPIN_HDR_LEN);
    meta_info_gen(&hdr, &meta, private_key, plaintext, 10, permission);


    for(int i = 0; i <  TX_BURST_SIZE; i++){
        meta.bufs_tx[i] = make_hairpin_pkt(mbuf_pool, &hdr, &meta);
    }
    

    if(thread_ctx->lconf->lcore_type == RXTX_CORE){
        hairpin_txrx(&meta, thread_ctx);
    }
    return 0;
}