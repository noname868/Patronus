/*test throughtput of client hello pkt*/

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

static inline int client_hello_rxtx(
    struct header_info *hdr,
    struct meta_info *meta,
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];
    uint64_t record_count = 0;
    uint64_t pkt_count = 0;

    uint64_t last = 0;
    uint64_t now = 0;

#ifdef FLOWLOG_ENABLE
    uint64_t start_time;
    struct flow_sta sta;
    memset(&sta, 0, sizeof(struct flow_sta));
    sta.time_last_print = start_time = rte_rdtsc();
#endif

    printf("start client hello throughput in core %d\n", rte_lcore_id());

    while(!force_quit && record_count < MAX_RECORD_COUNT){

        now = rte_rdtsc();

        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);

        struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);

        if(nb_rx){
            sta.total_rx += nb_rx;
            // nb_test3_rx[thread_ctx->lcore_id] += nb_rx;
            sta.total_rxB += bufs_rx[0]->pkt_len * nb_rx;
            rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        }

        // if(now - last > rte_get_tsc_hz()/1000){

        //     last = rte_rdtsc();

        for(int i = 0; i < TX_BURST_SIZE; i++){
            bufs_tx[i] = copy_pkt(mbuf_pool, &pkts[pkt_count%FLOW_NUM]);
            pkt_count++;
        }

        const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], bufs_tx, TX_BURST_SIZE);

        if(nb_tx){
            sta.total_tx += nb_tx;
            sta.total_txB += bufs_tx[0]->pkt_len * nb_tx;
        }
        if (nb_tx < TX_BURST_SIZE){
            rte_pktmbuf_free_bulk(bufs_tx + nb_tx, TX_BURST_SIZE - nb_tx);
        }
        // }
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HELLO_TYPE);
#endif

    return 0;
}

int client_hello_test_throughput(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct meta_info in_meta;  //client hello meta from ics 

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    unsigned int seed = 0xe88e1f8;
    private_key_gen(rand_r(&seed), private_key);

    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);   // no timestamp : TIMESTAMP_LEN -----> 0

    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 0);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);


    pkts = (struct pktbuf *)malloc(sizeof(struct pktbuf) * FLOW_NUM);
    for(int i = 0; i < FLOW_NUM; i++){
        hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, i);
        make_client_hello_pkt_buf(&ch_hdr, &in_meta, &pkts[i]);  
    }

    if(thread_ctx->lconf->lcore_type == RXTX_CORE)
    {
        client_hello_rxtx(&ch_hdr, &in_meta, thread_ctx);
    }

    return 0;
}



