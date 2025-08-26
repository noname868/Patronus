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

// #include "test_client_hello.hpp"
#include "pkt_gen.hpp"
#include "pkt_test.hpp"
#include "para.hpp"
#include "flowlog.hpp"



static rte_atomic64_t nb_ch_send; // number of client hello already send
static rte_atomic64_t nb_sh_rcv; // number of server hello already rcv
static bool is_rcv_ok = false;
static bool is_shared_key_gen = false;
static bool is_sh_finish = false; //is server hello finish
pthread_mutex_t hello_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t hello_cond = PTHREAD_COND_INITIALIZER;

static inline struct rte_mbuf *
make_client_hello_pkt(
    struct rte_mempool *mbuf_pool, struct header_info *hdr, struct meta_info *meta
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

    #ifndef CLIENT_HELLO_TEST
    uint8_t proto_type = 0x01;  // type of client hello
    buf[curr_ofs++] = proto_type;
    #endif

    #ifdef CLIENT_HELLO_TEST
    #ifdef RTT_VERSION
    uint8_t proto_type = 0x20;  // type of client hello
    buf[curr_ofs++] = proto_type;
    #endif
    #endif

    // five tuple
    memcpy(&buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += sizeof(struct flow_id);

    // public key
    memcpy(&buf[curr_ofs], meta->public_key, PUBLIC_KEY_LEN);
    curr_ofs += PUBLIC_KEY_LEN;

    // permission, temp one
    memcpy(&buf[curr_ofs], meta->permissions, PERMISSION_LEN);
    // curr_ofs += PERMISSION_LEN;

    return mp;
}


//is not satefy
int one_link_start(
    HashTable *ht, 
    struct header_info *hdr, 
    struct meta_info *meta, 
    struct thread_ctx *thread_ctx
){

    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];
    struct rte_mbuf *buf_ch; //buf for client hello
    uint8_t shared_secret[SHARE_KEY_LEN];

    //construct clien hello pkt and send

    buf_ch = make_client_hello_pkt(mbuf_pool, hdr, meta);

    #ifdef RTT_VERSION
    uint64_t *ts_p = rte_pktmbuf_mtod_offset(buf_ch, uint64_t *, HELLO_HDR_LEN);
    uint64_t ts_cycle = rte_rdtsc();
    *ts_p = rte_cpu_to_be_64(ts_cycle);
    buf_print(buf_ch);
    #endif

    uint16_t nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], &buf_ch, 1);
    if (nb_tx != 1){
        printf("send client hello pkt failed\n"); 
        rte_pktmbuf_free(buf_ch);
        return -1;
    }
    // printf("send client hello pkt successful\n");

    // rcv server hello pkt and process
    struct rte_mbuf *buf_sh[RX_BURST_SIZE];
    uint16_t nb_rx = 0;
    do{
        nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], buf_sh, RX_BURST_SIZE);
    }while(nb_rx == 0);
    // printf("rcv server hello pkt\n"); 

    for(int i = 0; i < nb_rx; i++){
        printf("ack pkt(%d) is:\n", i);
        
        if(buf_sh[i]->pkt_len != 187) continue;
        printf("rcv server hello pkt\n"); 
        buf_print(buf_sh[i]);
        uint8_t *server_public_key = rte_pktmbuf_mtod_offset(buf_sh[i], uint8_t *, 51);
        int ret = shared_secret_gen(meta->private_key, server_public_key, shared_secret);

        if(!hs_key_insert(ht, (unsigned char*)&meta->flow_id)) printf("ht table key insert failed\n");
        if(!hs_value_insert(ht, (unsigned char*)&meta->flow_id, shared_secret, SHARED_KEY)) printf("ht table value insert failed\n");
    }
    // printf("finish server hello pkt process\n"); 

    rte_pktmbuf_free_bulk(buf_sh, nb_rx);

    return 0;
}

void link_start_test(struct thread_ctx *thread_ctx){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    HashTable ht;
    initHashTable(&ht);

    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct meta_info in_meta;  //client hello meta from ics 
    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    private_key_gen(0xe88e1f8b9e8b33a2, private_key);
    
    #ifdef THROUGHPUT_VERSION
    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);
    #endif

    #ifdef CLIENT_HELLO_TEST
    #ifdef RTT_VERSION
    hdr_info_gen(&ch_hdr, HELLO_TYPE, TIMESTAMP_LEN);
    #endif
    #endif

    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 0);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);

    printf("start link start test\n");
    for(int i = 0; i < FLOW_NUM; i++){
        hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, i);
        // all_link_start(&ch_hdr, &in_hdr, &in_meta, thread_ctx);
        one_link_start(&ht, &ch_hdr, &in_meta, thread_ctx);
    }
}

int inline 
pkt_batch_send(struct lcore_configuration *lconf, struct rte_mbuf **buf_ch, size_t batch_size){
    
    //insert timestamp
    #ifdef CLIENT_HELLO_TEST
    #ifdef RTT_VERSION
    uint64_t *ts_p = rte_pktmbuf_mtod_offset(*buf_ch, uint64_t *, ENCRY_HELLO_HDR_LEN + ETH_IPV4_HDR_LEN);
    uint64_t ts_cycle = rte_rdtsc();
    *ts_p = rte_cpu_to_be_64(ts_cycle);
    buf_print(*buf_ch);

printf("test1.\n");
printf("ts_p is %ld\n", ts_cycle);
    #endif
    #endif
    
    uint16_t nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], buf_ch, batch_size);
    if (nb_tx < batch_size){
        rte_pktmbuf_free_bulk(buf_ch + nb_tx, batch_size - nb_tx);
        return nb_tx;
    }
    return nb_tx;
}

//send client hello in full rate
int inline 
client_hello_wait_send(
    struct header_info *ch_hdr,
    struct header_info *in_hdr,
    struct meta_info *in_meta,
    struct thread_ctx *thread_ctx,
    int pkt_type
){
    struct lcore_configuration *lconf = thread_ctx->lconf;
    struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    struct rte_mbuf *buf_ch[TX_BURST_SIZE];
    uint64_t flow_id = 0;

    while(flow_id < FLOW_NUM){
        if(rte_atomic64_read(&nb_sh_rcv) > rte_atomic64_read(&nb_ch_send)) continue;
        hdrmeta_update(in_hdr, in_meta, pkt_type, flow_id);
        buf_ch[0] = make_client_hello_pkt(mbuf_pool, ch_hdr, in_meta);
        buf_print(buf_ch[0]);
        uint16_t nb_tx = pkt_batch_send(lconf, buf_ch, 1);
        // if(nb_tx == 1) printf("client hello (%ld) send\n", flow_id);

        if(!hs_key_insert(thread_ctx->flow_ht, (unsigned char*)&in_meta->flow_id)) 
            printf("ht table key insert failed\n");
        if(!hs_value_insert(thread_ctx->flow_ht, (unsigned char*)&in_meta->flow_id, (unsigned char*)&in_meta->private_key, PRIVATE_KEY)) 
            printf("ht table private insert failed\n");

        flow_id ++;
        rte_atomic64_add(&nb_ch_send, 1);
    }
    printf("finish %d client hello pkts send\n", FLOW_NUM);

    return 0;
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

//rcv server hello in full rate
void inline 
server_hello_rcv(
    struct thread_ctx *thread_ctx
){
    struct lcore_configuration *lconf = thread_ctx->lconf;

    // rcv server hello pkt and process
    struct rte_mbuf *buf_sh[RX_BURST_SIZE];
    uint64_t finish_link = 0;

    pthread_mutex_lock(&hello_mutex);
    is_rcv_ok = true;
    // pthread_cond_broadcast(&hello_cond);
    pthread_mutex_unlock(&hello_mutex);

printf("Running server_hello_rcv on core %d\n", rte_lcore_id());


    struct rte_eth_stats stats;
rte_eth_stats_get(lconf->port, &stats);
printf("Received packets: %lu\n", stats.ipackets);
printf("Dropped packets: %lu\n", stats.imissed);


    while(finish_link < FLOW_NUM){
        const uint16_t nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], buf_sh, 128);
        #ifdef CLIENT_HELLO_TEST
        #ifdef RTT_VERSION
        uint64_t ts_rx = rte_rdtsc();
        for(int i = 0; i < nb_rx; i++){
            client_hello_pkt_process(thread_ctx, buf_sh[i], ts_rx);
        }
        #endif
        #endif

        if(nb_rx == 0) continue;

        for(int i = 0; i < nb_rx; i++){
            printf("pkt %d, length: %d\n", i, buf_sh[i]->pkt_len);
            // buf_print(buf_sh[i]);
            if(buf_sh[i]->pkt_len != 115) continue;
            // printf("server hello rcv\n");
            // buf_print(buf_sh[i]);

            unsigned char *flow_id = rte_pktmbuf_mtod_offset(buf_sh[i], uint8_t *, 35);
            uint8_t *server_public_key = rte_pktmbuf_mtod_offset(buf_sh[i], uint8_t *, 51);

            if(!hs_value_insert(thread_ctx->flow_ht, flow_id, server_public_key, SERVER_PUBKEY)) 
                printf("ht table shared key insert failed\n");
            
            rte_atomic64_add(&nb_sh_rcv, 1);
            finish_link++;
        }
        rte_pktmbuf_free_bulk(buf_sh, nb_rx);
    }
    printf("%ld link finish handshake\n", finish_link);
}

void all_link_start_init(void){
    rte_atomic64_init(&nb_ch_send);
    rte_atomic64_init(&nb_sh_rcv);
    pthread_mutex_init(&hello_mutex, NULL);
}

void all_link_share_key_gen(
    struct header_info *in_hdr,
    struct meta_info *in_meta,
    struct thread_ctx *thread_ctx,
    int pkt_type
){

printf("in all_link_share_key_gen\n");
print_hex((unsigned char*)&in_meta->flow_id, 16);

    for(uint64_t i = 0; i < FLOW_NUM; i++){
        uint8_t shared_secret[SHARE_KEY_LEN];
        hdrmeta_update(in_hdr, in_meta, pkt_type, i);

        uint8_t *private_key = hs_key_lookup(thread_ctx->flow_ht, (unsigned char*)&in_meta->flow_id, PRIVATE_KEY);
        uint8_t *server_public_key = hs_key_lookup(thread_ctx->flow_ht, (unsigned char*)&in_meta->flow_id, SERVER_PUBKEY);

        int ret = shared_secret_gen(private_key, server_public_key, shared_secret);
        if(!hs_value_insert(thread_ctx->flow_ht, (unsigned char*)&in_meta->flow_id, shared_secret, SHARED_KEY)) 
            printf("ht table shared key insert failed\n");
    }
    printf("%d link finish shared key gen\n", FLOW_NUM);
}

void all_link_start(
    struct header_info *ch_hdr,
    struct header_info *in_hdr,
    struct meta_info *in_meta,
    struct thread_ctx *thread_ctx,
    int pkt_type
){
    //check if core is enough
    if(thread_ctx->lcore_nb < 2){
        printf("%d cores are not enough for link start.\n", thread_ctx->lcore_nb);
        return;
    }

    if(thread_ctx->lconf->vid == 0){
        if(thread_ctx->lconf->lcore_type != TX_CORE){
            printf("Error: core %d do not support tx\n", rte_lcore_id());
            return;
        }else{
            printf("core %d send client hello and genrate shared key\n", rte_lcore_id());
        }

        while(!is_rcv_ok) usleep(10);
        printf("start client hello send\n");
        client_hello_wait_send(ch_hdr, in_hdr, in_meta, thread_ctx, pkt_type);

        while(!is_sh_finish) usleep(10);
        printf("start shared key gen\n");
        all_link_share_key_gen(in_hdr, in_meta, thread_ctx, pkt_type);

        pthread_mutex_lock(&hello_mutex);
        is_shared_key_gen = true;
        pthread_cond_broadcast(&hello_cond);
        pthread_mutex_unlock(&hello_mutex);

        while(!is_sh_finish || !is_shared_key_gen) usleep(10);

        printf("want rcv sevser hello\n");

    }else if(thread_ctx->lconf->vid == thread_ctx->nb_txcore + thread_ctx->nb_rxcore){//  thread_ctx->nb_txcore + thread_ctx->nb_rxcore
        if(thread_ctx->lconf->lcore_type != RXTX_CORE){
            printf("Error: core %d do not support rx\n", rte_lcore_id());
            return;
        }else{
            printf("core %d send server hello pkts\n", rte_lcore_id());
        }

struct rte_eth_dev_info dev_info;
rte_eth_dev_info_get(thread_ctx->lconf->port, &dev_info);

        server_hello_rcv(thread_ctx);

        pthread_mutex_lock(&hello_mutex);
        is_sh_finish = true;
        pthread_cond_broadcast(&hello_cond);
        pthread_mutex_unlock(&hello_mutex);

        while(!is_sh_finish || !is_shared_key_gen) usleep(1000);
    }else{
        printf("core %d wait\n", rte_lcore_id());

        pthread_mutex_lock(&hello_mutex);
        while (!is_sh_finish || !is_shared_key_gen) pthread_cond_wait(&hello_cond, &hello_mutex);
        pthread_mutex_unlock(&hello_mutex);        

        printf("core %d finish wait\n", rte_lcore_id());
    }

    return;
}

#ifdef RTT_VERSION
int client_hello_rxtx(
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

    printf("start client hello test in core %d\n", rte_lcore_id());

    uint64_t ts_now;

    while(!force_quit && record_count < MAX_RECORD_COUNT){

        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);
        if(sta.total_tx == sta.total_rx){
            uint64_t *ts_p = rte_pktmbuf_mtod_offset(meta->bufs_tx[0], uint64_t *, HELLO_HDR_LEN);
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
            sta.total_rx += client_hello_pkt_process(thread_ctx, bufs_rx[i], ts_now);
            sta.total_rxB += bufs_rx[i]->pkt_len;  
        }
        
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HELLO_TYPE);
#endif

    return 0;
}

#endif

#ifdef THROUGHPUT_VERSION

#define TARGET_GAP         32      // 期望维持的收发差值
#define BURST_ADAPT_STEP   8       // 突发量调整步长
#define TX_DRAIN_US        100     // 发送队列排空检测周期

int client_hello_rxtx(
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
        
        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], 
                         bufs_rx, RX_BURST_SIZE);
        if (nb_rx > 0) {
            sta.total_rx += nb_rx;
            sta.total_rxB += nb_rx * bufs_rx[0]->pkt_len;
            rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        }

        cur_tsc = rte_rdtsc();
        diff_tsc = cur_tsc - prev_tsc;
        
        int current_gap = sta.total_tx - sta.total_rx;
        if (current_gap < TARGET_GAP) {
            const int nb_tx = rte_eth_tx_burst(lconf->port, lconf->tx_queue_list[0], meta->bufs_tx, TX_BURST_SIZE);
            sta.total_tx += nb_tx;
            sta.total_txB += meta->bufs_tx[0]->pkt_len * nb_tx;

        }

        if (nb_rx == 0 && current_gap >= TARGET_GAP) {
            rte_pause(); 
        }

        if(sta.total_tx > 4000) break;
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, HELLO_TYPE);
#endif
    return 0;

}

#endif


int client_hello_test(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct meta_info in_meta;  //client hello meta from ics 

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    unsigned int seed = 0xe88e1f8;
    private_key_gen(rand_r(&seed), private_key);

    // hdr_info_gen(&in_hdr, ENCRY_TEST_1_TYPE, 0);
    // meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);
    // hdr_info_gen(&ecy1_hdr, ENCRY_TEST_1_TYPE, 0);

    #ifdef THROUGHPUT_VERSION
    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);
    #endif

    #ifdef RTT_VERSION
    hdr_info_gen(&ch_hdr, HELLO_TYPE, TIMESTAMP_LEN);
    #endif

    hdr_info_gen(&in_hdr, ICS_NORMAL_TYPE, 0);
    meta_info_gen(&in_hdr, &in_meta, private_key, plaintext, 10, permission);

int pkt_count = 0;
struct rte_mempool *mbuf_pool = thread_ctx->mbuf_pool[thread_ctx->lconf->mbuf_poll_id[0]];

    for(int i = 0; i < TX_BURST_SIZE; i++){
        hdrmeta_update(&in_hdr, &in_meta, ICS_NORMAL_TYPE, pkt_count%FLOW_NUM); // just one, pkt_count/NUM
        in_meta.bufs_tx[i] = make_client_hello_pkt(mbuf_pool, &ch_hdr, &in_meta);
    // printf("send what in ics normal pkt.\n");
    // buf_print(in_meta.bufs_tx[i]);
        pkt_count++;
    }

    if(thread_ctx->lconf->lcore_type == RXTX_CORE)
    {
        client_hello_rxtx(&ch_hdr, &in_meta, thread_ctx);
    }
    // else if(thread_ctx->lconf->lcore_type == RX_CORE)
    // {
    //     hello_ics_normal_rx(&in_hdr, &in_meta, thread_ctx);
    // }
    // }else
    // {
    //     hello_ics_normal_tx(&in_hdr, &in_meta, thread_ctx);
    // }

    return 0;
}
