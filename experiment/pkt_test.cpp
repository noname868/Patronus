#include <cstdlib>
#include <cstring>
#include <string>
#include <iostream>
#include <csignal>

#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <inttypes.h>
#include <unistd.h> //For sleep()
#include <math.h> //For pow()
#include <sys/time.h>
#include <pcap.h>
#include <openssl/ec.h>
#include <openssl/ecdsa.h>
#include <openssl/obj_mac.h>
#include <openssl/err.h>

#include <rte_common.h>
#include <rte_log.h>
#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_cycles.h>
#include <rte_lcore.h>
#include <rte_prefetch.h>
#include <rte_ip.h>
#include <rte_memcpy.h>

#include "para.hpp"
#include "flowlog.hpp"
#include "pkt_test.hpp"
#include "pkt_gen.hpp"

#include "hls_utils.hpp"

volatile bool force_quit = false;

static void signal_handler(int signum)
{
    if (signum == SIGINT || signum == SIGTERM) {
        printf("\n\nSignal %d received, preparing to exit...\n", signum);
        force_quit = true;
    }
}

static int lcore_main(struct thread_ctx *thread_ctx){
    #ifdef TRACE_TEST
    net_stream net_rx;
    trace_init(net_rx);
    trace_send(net_rx, thread_ctx);
    #endif

    #ifdef SIMPLE_TEST
    simple_test(thread_ctx);
    #endif

    #ifdef CLIENT_HELLO_TEST
        // link_start_test(thread_ctx);
        #ifdef THROUGHPUT_VERSION
        client_hello_test_throughput(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        client_hello_test_rtt(thread_ctx);
        #endif
    #endif

    #ifdef ICS_NORMAL_TEST
        // ics_normal_test(thread_ctx);
        // hello_ics_normal_single_test(thread_ctx);
        #ifdef THROUGHPUT_VERSION
        hello_ics_normal_test_throughput(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        hello_ics_normal_test_rtt(thread_ctx);
        #endif
    #endif

    #ifdef ICS_NORMAL_TEST_CASESTUDY
        #ifndef RTT_VERSION
        hello_ics_normal_test_casestudy(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        hello_ics_normal_test_rtt_casestudy(thread_ctx);
        #endif
    #endif

    #ifdef ENCRY_NORMAL_TEST
        // encry_normal_test(thread_ctx);
        // hello_encry_normal_single_test(thread_ctx);
        #ifdef THROUGHPUT_VERSION
        hello_encry_normal_test_throughput(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        hello_encry_normal_test_rtt(thread_ctx);
        #endif
        #ifdef THROUGHPUT_VERSION_FROM_DAT
        hello_encry_normal_test_throughput_from_dat(thread_ctx);
        #endif
    #endif

    #ifdef ENCRY_TEST_1
        // encry_test_1_single(thread_ctx);
        #ifdef THROUGHPUT_VERSION
        encry_test_1_throughput(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        encry_test_1_rtt(thread_ctx);
        #endif
    #endif

    #ifdef ENCRY_TEST_2

    encry_test_2(thread_ctx);
    // encry_test_2_single(thread_ctx);
    
    #endif

    #ifdef ENCRY_TEST_3
        // encry_test_3_single(thread_ctx);
        #ifdef THROUGHPUT_VERSION
        encry_test_3_throughput(thread_ctx);
        #endif
        #ifdef RTT_VERSION
        encry_test_3_rtt(thread_ctx);
        #endif
    #endif

    #ifdef ENCRY_TEST_4
    encry_test_4(thread_ctx);
    // encry_test_4_single(thread_ctx);
    #endif

    #ifdef ENCRY_TEST_5
    encry_test_5(thread_ctx);
    // encry_test_5_single(thread_ctx);
    #endif

    #ifdef HAIRPIN_TEST
    hairpin_test(thread_ctx);
    #endif

    return 0;
}


static int
launch_one_lcore(__attribute__((unused)) void *arg){
    // uint32_t lcore_id = rte_lcore_index(rte_lcore_id());
    uint32_t lcore_id = rte_lcore_id();
    struct thread_ctx *thread_ctx = ((struct thread_ctx *)arg) + lcore_id;
    if(thread_ctx->lcore_id != lcore_id){
        printf("ctx assign error in core %d", lcore_id);
        return -1;
    }
	lcore_main(thread_ctx);
	return 0;
}

int main(int argc, char *argv[])
{    
    /* Setup signal handler. */
    force_quit = false;
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    struct timeval timetag; 
    unsigned int enabled_port = 0;
    struct init_ctx dpdk_init_ctx = {
        .enabled_port = enabled_port,
    };

    uint32_t n_lcores = dpdk_init(argc, argv, &dpdk_init_ctx);

#ifdef FLOWLOG_ENABLE
    flowlog_init();
    latencylog_init();
    stagetimelog_init();
#endif

    gettimeofday(&timetag, NULL);
    unsigned lcore_id;
    struct thread_ctx *thread_ctxs = (struct thread_ctx *) calloc(MAX_LCORES, sizeof(struct thread_ctx));
    HashTable flow_ht;
    initHashTable(&flow_ht);
    for (int i = 0; i < MAX_LCORES; i++){
        thread_ctxs[i].lcore_nb = n_lcores;
        thread_ctxs[i].nb_txcore = dpdk_init_ctx.nb_txcore;
        thread_ctxs[i].nb_rxcore = dpdk_init_ctx.nb_rxcore;
        thread_ctxs[i].nb_txrxcore = dpdk_init_ctx.nb_txrxcore;
        thread_ctxs[i].lcore_id = i;
        thread_ctxs[i].mbuf_pool = dpdk_init_ctx.pktmbuf_pool;
        thread_ctxs[i].lconf = &(dpdk_init_ctx.lcore_conf[i]);
        thread_ctxs[i].flow_ht = &flow_ht;
        rte_eth_macaddr_get(thread_ctxs[i].lconf->port, &thread_ctxs[i].eth_dev);
    }    
    
    all_link_start_init();
    
    rte_eal_mp_remote_launch((lcore_function_t *)launch_one_lcore, thread_ctxs, CALL_MAIN);
    RTE_LCORE_FOREACH_WORKER(lcore_id){
        if (rte_eal_wait_lcore(lcore_id) < 0) {
            int ret = -1;
            break;
        } 
    }

#ifdef FLOWLOG_ENABLE
    #ifdef CLIENT_HELLO_TEST
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, HELLO_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, HELLO_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ICS_NORMAL_TEST
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ICS_NORMAL_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ICS_NORMAL_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ICS_NORMAL_TEST_CASESTUDY
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ICS_NORMAL_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ICS_NORMAL_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_NORMAL_TEST
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_NORMAL_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_NORMAL_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_TEST_1
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_1_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_1_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_TEST_2
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_2_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_2_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_TEST_3
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_3_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_3_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_TEST_4
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_4_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_4_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef ENCRY_TEST_5
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_5_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, ENCRY_TEST_5_TYPE)) printf("finish latency flowlog print\n");
    #endif

    #ifdef HAIRPIN_TEST
    if(!flowlog_print(timetag, dpdk_init_ctx.n_lcores, HAIRPIN_TYPE)) printf("finish throughput flowlog print\n");
    if(!latencylog_print(timetag, dpdk_init_ctx.n_lcores, HAIRPIN_TYPE)) printf("finish latency flowlog print\n");
    #endif
    
    
#endif


APP_RTE_CLEANUP:
    printf("Closing port %u... ", enabled_port);
    rte_eth_dev_stop(enabled_port);
    rte_eth_dev_close(enabled_port);
    printf("Done.\n");

    return 0;
}