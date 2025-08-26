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

#include "test_encry_test_5.hpp"


#include "pkt_test.hpp"
#include "hashtable.hpp"
#include "pkt_gen.hpp"
#include "flowlog.hpp"

static struct pktbuf *pkts;

// make encry test5 pkt
static inline struct rte_mbuf *
make_encry_test5_pkt(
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
    uint8_t proto_type = 0x14;  // type of encry test3
    buf[curr_ofs++] = proto_type;

    // test5_pkt_len
    uint8_t test5_pkt_len[4] = {0};
    test5_pkt_len[3] =  pkt_len;
    memcpy(&buf[curr_ofs], test5_pkt_len, 4); 

    return mp;
}



// make encry test5 pkt
void make_encry_test5_pkt_buf(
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

    // proto type
    uint8_t proto_type = 0x14;  // type of encry test3
    pkt_buf->buf[curr_ofs++] = proto_type;

    // test5_pkt_len
    uint8_t test5_pkt_len[4] = {0};
    test5_pkt_len[3] =  pkt_len; //?
    memcpy(&pkt_buf->buf[curr_ofs], test5_pkt_len, 4); 

}

void inline test5_pkt_process(struct thread_ctx *thread_ctx, struct rte_mbuf *pkt_buf, uint64_t ts_rx){
    bool is_ip = (rte_cpu_to_be_16(*rte_pktmbuf_mtod_offset(pkt_buf, uint16_t *, 12)) == 0x0800) ? true : false; 
    bool is_encry = (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 23) == 0xa0)   ? true : false; 
    bool is_test5 = (*rte_pktmbuf_mtod_offset(pkt_buf, uint8_t * , 34) == 0x55)   ? true : false; 

    uint32_t id = thread_ctx->lcore_id;
    if(is_ip && is_encry && is_test5){
        rtt[id][nb_test5_rx[id]] = ts_rx - rte_cpu_to_be_64(*rte_pktmbuf_mtod_offset(pkt_buf, uint64_t *, 98));
        int ofs = 8;
        for (int i = 0; i < 8; i++)
        {
            stage_time[id][i][nb_test5_rx[id]] = rte_cpu_to_be_32(*rte_pktmbuf_mtod_offset(pkt_buf, uint32_t *, 98 + ofs));
            ofs += 4;
        }
        nb_test5_rx[id]++;
    }
}



int encry_test_5_txrx(
    struct header_info *hdr,
    struct meta_info *meta,
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;

    printf("start encry test5 pkt send in core %d\n", rte_lcore_id());
    
    uint64_t record_count = 0;
    uint64_t pkt_count = 0;
#ifdef FLOWLOG_ENABLE
    uint64_t start_time;
    struct flow_sta sta;
    memset(&sta, 0, sizeof(struct flow_sta));
    sta.time_last_print = start_time = rte_rdtsc();
#endif

    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];


    while(!force_quit && record_count < MAX_RECORD_COUNT){
        struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];


        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);
       
            const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);

            if(nb_rx){
                sta.total_rx += nb_rx;
                nb_test5_rx[thread_ctx->lcore_id] += nb_rx;
                sta.total_rxB += bufs_rx[0]->pkt_len * nb_rx;
                buf_print(bufs_rx[0]);
                rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
            }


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
                rte_pktmbuf_free_bulk(meta->bufs_tx + nb_tx, TX_BURST_SIZE - nb_tx);
            } 
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ENCRY_TEST_5_TYPE);
#endif

    return 0;
}

int encry_test_5_single(struct thread_ctx *thread_ctx){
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
    hdr_info_gen(&hdr, ENCRY_TEST_5_TYPE, 0);
    meta_info_gen(&hdr, &meta, private_key, plaintext, 10, permission);


    struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
    struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

    hdrmeta_update(&hdr, &meta, ENCRY_TEST_5_TYPE, 0);
    bufs_tx[0] = make_encry_test5_pkt(mbuf_pool, &hdr, &meta);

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

int encry_test_5(struct thread_ctx *thread_ctx){
    struct header_info ecy1_hdr; //encrypt test 1 pkt
    struct meta_info in_meta;  //client hello meta from ics 

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    hdr_info_gen(&ecy1_hdr, ENCRY_TEST_5_TYPE, 0);
    meta_info_gen(&ecy1_hdr, &in_meta, private_key, plaintext, 10, permission);

    pkts = (struct pktbuf *)malloc(sizeof(struct pktbuf) * FLOW_NUM);
    for(int i = 0; i < FLOW_NUM; i++){
        hdrmeta_update(&ecy1_hdr, &in_meta, ENCRY_TEST_5_TYPE, i); // just one, pkt_count/NUM
        make_encry_test5_pkt_buf(&ecy1_hdr, &in_meta, &pkts[i]);
// print_hex((uint8_t *)&pkts[i], pkts[i].pkt_len);
        
    }

    if(thread_ctx->lconf->lcore_type == RXTX_CORE){
        encry_test_5_txrx(&ecy1_hdr, &in_meta, thread_ctx);
    }
    return 0;
}



