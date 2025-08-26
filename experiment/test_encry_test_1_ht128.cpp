/*test rtt in test1, just one core: sudo ./build/pkt_test -l 16-17 -a 31:00.0 -- -m 2 -t 1 -r 0 -b 1*/

// make tcp pkt
#include <fstream>
#include <algorithm>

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

#include "test_encry_test_1.hpp"

#include "pkt_test.hpp"
#include "hashtable.hpp"
#include "pkt_gen.hpp"
#include "flowlog.hpp"

static struct pktbuf *pkts;

#define CSV_PATH "../fpga_dma_driver/128bit_random_array.csv" 

bool read_memory_key_from_csv(const std::string& filepath, uint32_t row_index, uint8_t flow_id[EN_FLOWID_LEN]) {
    std::ifstream infile(filepath);
    if (!infile.is_open()) {
        std::cerr << "无法打开文件: " << filepath << std::endl;
        return false;
    }

    std::string line;
    uint32_t current_row = 0;

    while (std::getline(infile, line)) {
        if (current_row == row_index) {
            if (line.size() < 2 || line.substr(0, 2) != "0x") {
                std::cerr << "无效的十六进制格式: " << line << std::endl;
                return false;
            }
            std::string hex_str = line.substr(2);  // 去掉 "0x"

            if (hex_str.size() != 2 * EN_FLOWID_LEN) {
                std::cerr << "十六进制字符串长度不匹配: " << hex_str << std::endl;
                return false;
            }

            for (size_t i = 0; i < EN_FLOWID_LEN; ++i) {
                std::string byte_str = hex_str.substr(2 * i, 2);  
                flow_id[i] = static_cast<uint8_t>(std::stoul(byte_str, nullptr, 16));
            }
            return true;
        }
        current_row++;
    }

    std::cerr << "未找到第 " << row_index << " 行" << std::endl;
    return false;
}


// make encry test1 pkt
static void make_encry_test1_pkt_buf(
    struct header_info *hdr,
    struct meta_info *meta,
    struct pktbuf *pkt_buf,
    int i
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
    uint8_t proto_type = 0x10;  // type of encry test1
    pkt_buf->buf[curr_ofs++] = proto_type;

    // flow id
    uint8_t flow_id[EN_FLOWID_LEN] = {0};
    read_memory_key_from_csv(CSV_PATH, i, flow_id);
    std::reverse(flow_id, flow_id + EN_FLOWID_LEN);
    memcpy(&pkt_buf->buf[curr_ofs], flow_id, EN_FLOWID_LEN); 
    // memcpy(&pkt_buf->buf[curr_ofs], &meta->flow_id, sizeof(struct flow_id)); 
    curr_ofs += EN_FLOWID_LEN;

    // memory id
    uint8_t memory_key[MEMORY_KEY_LEN] = {0x00, 0x00, 0x82, 0x00, 0x00, 0x26};
    memcpy(&pkt_buf->buf[curr_ofs], memory_key, MEMORY_KEY_LEN); 
    curr_ofs += MEMORY_KEY_LEN;

    // ket count
    int8_t memory_counter[2] = {0};
    memory_counter[1] = MEMORY_KEY_COUNTER;
    memcpy(&pkt_buf->buf[curr_ofs], memory_counter, MEMORY_COUNTER_LEN); 
}


static inline int encry_test_1_txrx(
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

    printf("start test1 throughput for ht128 in core %d\n", rte_lcore_id());

    while(!force_quit && record_count < MAX_RECORD_COUNT){

        record_count += flowlog_update(&sta, thread_ctx->lcore_id, record_count);

        struct rte_mbuf *bufs_tx[TX_BURST_SIZE];
        struct rte_mbuf *bufs_rx[RX_BURST_SIZE];

        const int nb_rx = rte_eth_rx_burst(lconf->port, lconf->rx_queue_list[0], bufs_rx, RX_BURST_SIZE);

        for(int i = 0; i < nb_rx; i++){
            if((*rte_pktmbuf_mtod_offset(bufs_rx[i], uint8_t * , 34) == 0x51)) sta.total_rx += 1;
        }

        if(nb_rx){
           
            nb_test1_rx[thread_ctx->lcore_id] += nb_rx;
            sta.total_rxB += bufs_rx[0]->pkt_len * nb_rx;
            rte_pktmbuf_free_bulk(bufs_rx, nb_rx);
        }

        if(sta.total_tx == sta.total_rx){
            for(int i = 0; i < TX_BURST_SIZE; i++){
                bufs_tx[i] = copy_pkt(mbuf_pool, &pkts[pkt_count%1048000]);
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
    
        }

        
    }

#ifdef FLOWLOG_ENABLE
    flowlog_finish(&sta, thread_ctx->lcore_id, start_time, ENCRY_TEST_1_TYPE);
#endif

    return 0;
}


int encry_test_1_throughput(struct thread_ctx *thread_ctx){
    struct header_info ch_hdr; //client hello pkt
    struct header_info in_hdr; //ics normal pkt
    struct header_info ecy1_hdr; //encrypt test 1 pkt
    struct meta_info in_meta;  //client hello meta from ics 

    uint8_t private_key[PRIVATE_KEY_LEN];
    uint8_t plaintext[10] = {0};//placeholder
    uint8_t permission[PERMISSION_LEN] = {0};//placeholder

    unsigned int seed = 0xe88e1f8;
    private_key_gen(rand_r(&seed), private_key);

    hdr_info_gen(&ch_hdr, HELLO_TYPE, 0);
    hdr_info_gen(&ecy1_hdr, ENCRY_TEST_1_TYPE, 0);

    meta_info_gen(&ecy1_hdr, &in_meta, private_key, plaintext, 10, permission);
    // all_link_start(&ch_hdr, &ecy1_hdr, &in_meta, thread_ctx, ENCRY_TEST_1_TYPE);

    pkts = (struct pktbuf *)malloc(sizeof(struct pktbuf) * 1048000);
    for(int i = 0; i < 1048000; i++){
        // hdrmeta_update(&ecy1_hdr, &in_meta, ENCRY_TEST_1_TYPE, i);
        make_encry_test1_pkt_buf(&ecy1_hdr, &in_meta, &pkts[i], i); 
        if(i%10000 == 0) printf("i:%d\n", i); 
    }

    if(thread_ctx->lconf->lcore_type == RXTX_CORE){
        encry_test_1_txrx(&ecy1_hdr, &in_meta, thread_ctx);
    }
    return 0;
}



