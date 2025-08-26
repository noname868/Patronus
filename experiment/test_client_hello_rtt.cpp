/*
sudo ./build/pkt_test -l 16 -a 31:00.0 -- -m 2 -t 0 -r 0 -b 1
test client hello 
*/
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

#include "test_client_hello.hpp"
#include "pkt_gen.hpp"
#include "pkt_test.hpp"
#include "para.hpp"
#include "flowlog.hpp"

static struct pktbuf *pkts;

static inline void
make_client_hello_pkt_for_rtt_buf(
    struct header_info *hdr,
    struct meta_info *meta,
    struct pktbuf *pkt_buf
) {

    pkt_buf->pkt_len = hdr->pkt_len;
    uint16_t pkt_len = hdr->pkt_len;

    uint16_t curr_ofs = 0;
    // thernet header
    struct rte_ether_hdr *ether_h = (struct rte_ether_hdr *)&pkt_buf->buf[curr_ofs];
    fill_ethernet_header(ether_h, hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = (struct rte_ipv4_hdr *)&pkt_buf->buf[curr_ofs];
    fill_ipv4_header(ipv4_h, hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    //DIY part
    // proto type
    uint8_t proto_type = 0x20;  // type of client hello
    pkt_buf->buf[curr_ofs++] = proto_type;

    // five tuple
    memcpy(&pkt_buf->buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // public key
    memcpy(&pkt_buf->buf[curr_ofs], meta->public_key, PUBLIC_KEY_LEN);
    curr_ofs += PUBLIC_KEY_LEN;

    // permission, temp one
    memcpy(&pkt_buf->buf[curr_ofs], meta->permissions, PERMISSION_LEN);
    // curr_ofs += PERMISSION_LEN;
}  


static inline void
make_client_hello_pkt_buf(
    struct header_info *hdr,
    struct meta_info *meta,
    struct pktbuf *pkt_buf
) {

    pkt_buf->pkt_len = hdr->pkt_len;
    uint16_t pkt_len = hdr->pkt_len;

    uint16_t curr_ofs = 0;
    // thernet header
    struct rte_ether_hdr *ether_h = (struct rte_ether_hdr *)&pkt_buf->buf[curr_ofs];
    fill_ethernet_header(ether_h, hdr);
    curr_ofs += sizeof(struct rte_ether_hdr);

    // ip header
    struct rte_ipv4_hdr *ipv4_h = (struct rte_ipv4_hdr *)&pkt_buf->buf[curr_ofs];
    fill_ipv4_header(ipv4_h, hdr);
    curr_ofs += sizeof(struct rte_ipv4_hdr);

    //DIY part
    // proto type
    uint8_t proto_type = 0x01;  // type of client hello
    pkt_buf->buf[curr_ofs++] = proto_type;

    // five tuple
    memcpy(&pkt_buf->buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // public key
    memcpy(&pkt_buf->buf[curr_ofs], meta->public_key, PUBLIC_KEY_LEN);
    curr_ofs += PUBLIC_KEY_LEN;

    // permission, temp one
    memcpy(&pkt_buf->buf[curr_ofs], meta->permissions, PERMISSION_LEN);
    // curr_ofs += PERMISSION_LEN;
} 

int inline client_hello_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    if(likely((rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0xa0) 
               && (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 34) == 0x21))){
        uint32_t id = thread_ctx->lcore_id;

        rtt[id][nb_client_hello_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 51));

        // int ofs = 8;
        // for (int i = 0; i < 8; i++)
        // {
        //     stage_time[id][i][nb_client_hello_rx[id]] = rte_cpu_to_be_32(*rte_pktmbuf_mtod_offset(pkt_buf, uint32_t *, 53 + ofs));
        //     ofs += 4;
        // }

        nb_client_hello_rx[id]++;

        return 1;
    }
    return 0;
}

static inline int client_hello_rxtx(
    struct header_info *hdr,
    struct meta_info *meta,
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];
    uint64_t record_count = 0;
    uint64_t pkt_count = 0;

#ifdef FLOWLOG_ENABLE
    uint64_t start_time;
    struct flow_sta sta;
    memset(&sta, 0, sizeof(struct flow_sta));
    sta.time_last_print = start_time = rte_rdtsc();
#endif

    printf("start client hello test for rtt in core %d\n", rte_lcore_id());

    uint64_t ts_now;

    while(!force_quit && record_count < MAX_RECORD_COUNT){

        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);

        struct rte_mbuf *bufs_tx;
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

        if(sta.total_tx == sta.total_rx){

            bufs_tx = copy_pkt(mbuf_pool, &pkts[pkt_count%FLOW_NUM]);

            uint64_t *ts_p = rte_pktmbuf_mtod_offset(bufs_tx, uint64_t *, HELLO_HDR_LEN);
            ts_now = rte_rdtsc();
            *ts_p = rte_cpu_to_be_64(ts_now);

            const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &bufs_tx, 1);
            sta.total_tx += nb_tx;
            sta.total_txB += bufs_tx->pkt_len * nb_tx;

            if (nb_tx < 1){
                rte_pktmbuf_free_bulk(&bufs_tx + nb_tx, 1 - nb_tx);
            }
            pkt_count++;

        }
        
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);
        ts_now = rte_rdtsc();

        for(int i = 0; i < nb_rx; i++){
            sta.total_rx += client_hello_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;  
        }

        if (nb_rx > 0) {
            rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        }

        // if(sta.total_rx == 508) break;
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HELLO_TYPE);
#endif

    return 0;
}


int client_hello_test_rtt(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct meta_info in_meta;  //client hello meta from ics 

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    unsigned int seed = 0xe88e1f8;
    private_key_gen(rand_r(&seed), private_key);

    hdr_info_gen(&ch_hdr, HELLO_TYPE, TIMESTAMP_LEN);
    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 0);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);

    pkts = (struct pktbuf *)malloc(sizeof(struct pktbuf) * FLOW_NUM);
    for(int i = 0; i < FLOW_NUM; i++){
        hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, i);
        make_client_hello_pkt_for_rtt_buf(&ch_hdr, &in_meta, &pkts[i]);  
    }


    if(thread_ctx->lconf->lcore_type == RXTX_CORE)
    {
        client_hello_rxtx(&ch_hdr, &in_meta, thread_ctx);
    }

    return 0;
}
