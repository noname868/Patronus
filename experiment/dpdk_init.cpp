#include <iostream>

#include <getopt.h>
#include <rte_ethdev.h>
#include <rte_common.h>
#include <rte_log.h>
#include <rte_eal.h>
#include <rte_cycles.h>
#include <rte_lcore.h>
#include <rte_mbuf.h>
#include <rte_prefetch.h>
#include <rte_ether.h>
#include <rte_ip.h>

#include "dpdk_init.hpp"

#define RX_RING_SIZE 1024
#define TX_RING_SIZE 1024

#define NUM_MBUFS 4095
#define MBUF_SIZE   (2048+sizeof(struct rte_mbuf)+RTE_PKTMBUF_HEADROOM)
#define MBUF_CACHE_SIZE 32

#define RXTX_BOTH       1
#define RXTX_SEPERATE   2

inline int port_init(uint16_t port, uint32_t *n_lcores_p, struct init_ctx *dpdk_init_ctx)
{
	uint16_t rx_rings = 0, tx_rings = 0;
	uint16_t nb_rxd = RX_RING_SIZE;
	uint16_t nb_txd = TX_RING_SIZE;
	int retval;
	struct rte_eth_dev_info dev_info;
	struct rte_eth_txconf txconf;
    uint32_t n_lcores = 0;

    struct rte_eth_conf port_conf = {
        .rxmode = {
            .mq_mode = RTE_ETH_MQ_RX_RSS,
        },
        .rx_adv_conf = {
            .rss_conf = {
                .rss_key = NULL,
                .rss_hf = RTE_ETH_RSS_IP | RTE_ETH_RSS_TCP | RTE_ETH_RSS_UDP,
            },
        },
    };

	if (!rte_eth_dev_is_valid_port(port))
		return -1;

	retval = rte_eth_dev_info_get(port, &dev_info);
	if (retval != 0) {
		printf("Error during getting device (port %u) info: %s\n",
				port, strerror(-retval));
		return retval;
	}

	if (dev_info.tx_offload_capa & RTE_ETH_TX_OFFLOAD_MBUF_FAST_FREE)
		port_conf.txmode.offloads |=
			RTE_ETH_TX_OFFLOAD_MBUF_FAST_FREE;
    
    printf("create enabled cores\n\tcores: ");
    n_lcores = 0;
    for(unsigned int i = 0; i < MAX_LCORES; i++) {
        if(rte_lcore_is_enabled(i)) {
            n_lcores++;
            printf("%u ",i);
        }
    }
    printf("\n");
    *n_lcores_p = n_lcores;
    dpdk_init_ctx->n_lcores = n_lcores;

    // assign each lcore some RX & TX queues and a port
    uint32_t rx_queues_per_lcore = RX_QUEUE_PER_LCORE;
    uint32_t tx_queues_per_lcore = TX_QUEUE_PER_LCORE;
    rx_rings = n_lcores * RX_QUEUE_PER_LCORE;
    tx_rings = n_lcores * TX_QUEUE_PER_LCORE;

    uint32_t rx_queue_id = 0;
    uint32_t tx_queue_id = 0;
    uint32_t vid = 0;
    struct lcore_configuration *lcore_conf = dpdk_init_ctx->lcore_conf;
    for (unsigned int i = 0; i < MAX_LCORES; i++) {
        if(rte_lcore_is_enabled(i)) {
            lcore_conf[i].vid = vid++;
            lcore_conf[i].n_rx_queue = rx_queues_per_lcore;
            for (uint32_t j = 0; j < lcore_conf[i].n_rx_queue; j++) {
                lcore_conf[i].rx_queue_list[j] = rx_queue_id++;
            }
            lcore_conf[i].n_tx_queue = tx_queues_per_lcore;
            for (uint32_t j = 0; j < lcore_conf[i].n_tx_queue; j++) {
                lcore_conf[i].tx_queue_list[j] = tx_queue_id++;
            }
            lcore_conf[i].port = dpdk_init_ctx->enabled_port;
            std::cout << "init " << i <<  " core queue, rx queue_nb: " << lcore_conf[i].n_rx_queue << std::endl;
            std::cout << "init " << i <<  " core queue, tx queue_nb: " << lcore_conf[i].n_tx_queue << std::endl;
        }
        lcore_conf[i].lcore_type = RXTX_CORE;
    }

	/* Configuration the Ethernet device. */
	retval = rte_eth_dev_configure(port, rx_rings, tx_rings, &port_conf);
	if (retval != 0){
        rte_exit(EXIT_FAILURE,
                "Ethernet device configuration error: err=%d, port=%u\n", retval, port);
    }

	retval = rte_eth_dev_adjust_nb_rx_tx_desc(port, &nb_rxd, &nb_txd);
	if (retval != 0)
		return retval;

	/* Allocate and set up 1 RX queue per Ethernet port. */
    struct rte_mempool **pktmbuf_pool = dpdk_init_ctx->pktmbuf_pool;

    int rx_id = 0;
    for (unsigned int i = 0; i < MAX_LCORES; i++) {
        if(rte_lcore_is_enabled(i)) {
            for(int j = 0; j < RX_QUEUE_PER_LCORE; j++){
                // create mbuf pool
                printf("create mbuf pool\n");
                char name[50];
                sprintf(name,"mbuf_pool_%d",rx_id);
                lcore_conf[i].mbuf_poll_id[j] = rx_id;
                pktmbuf_pool[rx_id] = rte_mempool_create(
                    name,
                    NUM_MBUFS,
                    MBUF_SIZE,
                    MBUF_CACHE_SIZE,
                    sizeof(struct rte_pktmbuf_pool_private),
                    rte_pktmbuf_pool_init, NULL,
                    rte_pktmbuf_init, NULL,
                    rte_socket_id(),
                    0);
                if (pktmbuf_pool[rx_id] == NULL) {
                    rte_exit(EXIT_FAILURE, "cannot init mbuf_pool_%d\n", rx_id);
                }

                retval = rte_eth_rx_queue_setup(port, rx_id, nb_rxd,
                        rte_eth_dev_socket_id(port), NULL, pktmbuf_pool[rx_id]);
                if (retval < 0) {
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_rx_queue_setup: err=%d, port=%u\n", retval, port);
                }
                rx_id++;
            }
        }
    }

	txconf = dev_info.default_txconf;
	txconf.offloads = port_conf.txmode.offloads;
	/* Allocate and set up 1 TX queue per Ethernet port. */
    int tx_id = 0;
    for (unsigned int i = 0; i < MAX_LCORES; i++) {
        if(rte_lcore_is_enabled(i)) {
            for(int j = 0; j < TX_QUEUE_PER_LCORE; j++){
                int id = i * TX_QUEUE_PER_LCORE + j;
               	retval = rte_eth_tx_queue_setup(port, tx_id, nb_txd,
                        rte_eth_dev_socket_id(port), &txconf);
                if (retval < 0){
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_tx_queue_setup: err=%d, port=%u\n", retval, port);
                } 
                tx_id++;
            }

        }
    }

	/* Starting Ethernet port. 8< */
	retval = rte_eth_dev_start(port);
	/* >8 End of starting of ethernet port. */
	if (retval < 0)
		return retval;

	/* Display the port MAC address. */
	struct rte_ether_addr addr;
	retval = rte_eth_macaddr_get(port, &addr);
	if (retval != 0)
		return retval;

	printf("Port %u MAC: %02" PRIx8 " %02" PRIx8 " %02" PRIx8
			   " %02" PRIx8 " %02" PRIx8 " %02" PRIx8 "\n",
			port, RTE_ETHER_ADDR_BYTES(&addr));

	/* Enable RX in promiscuous mode for the Ethernet device. */
	retval = rte_eth_promiscuous_enable(port);
	/* End of setting RX port in promiscuous mode. */
	if (retval != 0)
		return retval;

	return 0;
}

//assign queue to rx core and tx core seperately
inline int port_init_sep(uint16_t port, uint32_t *n_lcores_p, struct init_ctx *dpdk_init_ctx)
{
	uint16_t rx_rings = 0, tx_rings = 0;
	uint16_t nb_rxd = RX_RING_SIZE;
	uint16_t nb_txd = TX_RING_SIZE;
	int retval;
	struct rte_eth_dev_info dev_info;
	struct rte_eth_txconf txconf;
    uint32_t n_lcores = 0;

    struct rte_eth_conf port_conf = {
        .rxmode = {
            .mq_mode = RTE_ETH_MQ_RX_RSS,
        },
        .rx_adv_conf = {
            .rss_conf = {
                .rss_key = NULL,
                .rss_hf = RTE_ETH_RSS_IP | RTE_ETH_RSS_TCP | RTE_ETH_RSS_UDP,
            },
        },
    };

	if (!rte_eth_dev_is_valid_port(port))
		return -1;

	retval = rte_eth_dev_info_get(port, &dev_info);
	if (retval != 0) {
		printf("Error during getting device (port %u) info: %s\n",
				port, strerror(-retval));
		return retval;
	}

	if (dev_info.tx_offload_capa & RTE_ETH_TX_OFFLOAD_MBUF_FAST_FREE)
		port_conf.txmode.offloads |=
			RTE_ETH_TX_OFFLOAD_MBUF_FAST_FREE;
    
    printf("create enabled cores\n\tcores: ");
    n_lcores = 0;
    for(unsigned int i = 0; i < MAX_LCORES; i++) {
        if(rte_lcore_is_enabled(i)) {
            n_lcores++;
            printf("%u ",i);
        }
    }
    printf("\n");
    *n_lcores_p = n_lcores;
    dpdk_init_ctx->n_lcores = n_lcores;
    if((dpdk_init_ctx->nb_txcore + dpdk_init_ctx->nb_rxcore + dpdk_init_ctx->nb_txrxcore) != n_lcores){
        printf("Error: the number of rx and tx core do not match number of enable cores\n");
        rte_exit(EXIT_FAILURE,
                "Error: the number of rx (%d) and tx (%d) core do not match number of enable cores (%d)\n",
                dpdk_init_ctx->nb_rxcore, dpdk_init_ctx->nb_txcore, n_lcores);
    }

	/* Configuration the Ethernet device. */
	retval = rte_eth_dev_configure(port, rx_rings, tx_rings, &port_conf);
	if (retval != 0){
        rte_exit(EXIT_FAILURE,
                "Ethernet device configuration error: err=%d, port=%u\n", retval, port);
    }

    retval = rte_eth_dev_adjust_nb_rx_tx_desc(port, &nb_rxd, &nb_txd);
	if (retval != 0)
		return retval;

    // assign each lcore some RX & TX queues and a port
    uint32_t rx_queues_per_lcore = RX_QUEUE_PER_LCORE;
    uint32_t tx_queues_per_lcore = TX_QUEUE_PER_LCORE;
    rx_rings = dpdk_init_ctx->nb_rxcore * RX_QUEUE_PER_LCORE;
    tx_rings = dpdk_init_ctx->nb_txcore * TX_QUEUE_PER_LCORE;

    uint32_t rx_queue_id = 0;
    uint32_t tx_queue_id = 0;
    uint32_t vid = 0;
    uint16_t mbuf_id = 0;
    struct lcore_configuration *lcore_conf = dpdk_init_ctx->lcore_conf;
    struct rte_mempool **pktmbuf_pool = dpdk_init_ctx->pktmbuf_pool;

    txconf = dev_info.default_txconf;
	txconf.offloads = port_conf.txmode.offloads;
    for (unsigned int i = 0; i < MAX_LCORES; i++) {
        if(!rte_lcore_is_enabled(i)) continue;
        
        //allocate mbuf pool
        printf("create mbuf pool\n");
        char name[50];
        sprintf(name,"mbuf_pool_%d",mbuf_id);
        lcore_conf[i].mbuf_poll_id[0] = mbuf_id;
        pktmbuf_pool[mbuf_id] = rte_mempool_create(
            name,
            NUM_MBUFS,
            MBUF_SIZE,
            MBUF_CACHE_SIZE,
            sizeof(struct rte_pktmbuf_pool_private),
            rte_pktmbuf_pool_init, NULL,
            rte_pktmbuf_init, NULL,
            rte_socket_id(),
            0);
        if (pktmbuf_pool[mbuf_id] == NULL) {
            rte_exit(EXIT_FAILURE, "cannot init mbuf_pool_%d\n", mbuf_id);
        }

        // 0-x tx cores; x-n rx cores
        if(vid < dpdk_init_ctx->nb_txcore){
            lcore_conf[i].vid = vid++;
            lcore_conf[i].n_tx_queue = tx_queues_per_lcore;
            for (uint32_t j = 0; j < lcore_conf[i].n_tx_queue; j++) {
                lcore_conf[i].tx_queue_list[j] = tx_queue_id;

                retval = rte_eth_tx_queue_setup(port, tx_queue_id, nb_txd,
                rte_eth_dev_socket_id(port), &txconf);
                if (retval < 0){
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_tx_queue_setup: err=%d, port=%u\n", retval, port);
                } 

                tx_queue_id++;
            }
            lcore_conf[i].port = dpdk_init_ctx->enabled_port;
            lcore_conf[i].lcore_type = TX_CORE;
        }else if (vid < (dpdk_init_ctx->nb_txcore + dpdk_init_ctx->nb_rxcore)){
            lcore_conf[i].vid = vid++;
            lcore_conf[i].n_rx_queue = rx_queues_per_lcore;
            for (uint32_t j = 0; j < lcore_conf[i].n_rx_queue; j++) {
                lcore_conf[i].rx_queue_list[j] = rx_queue_id;
                
                retval = rte_eth_rx_queue_setup(port, rx_queue_id, nb_rxd,
                rte_eth_dev_socket_id(port), NULL, pktmbuf_pool[mbuf_id]);
                if (retval < 0) {
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_rx_queue_setup: err=%d, port=%u\n", retval, port);
                }

                rx_queue_id++;
            }
            
            lcore_conf[i].port = dpdk_init_ctx->enabled_port;
            lcore_conf[i].lcore_type = RX_CORE;
        }else{
            lcore_conf[i].vid = vid++;
            lcore_conf[i].n_tx_queue = tx_queues_per_lcore;
            lcore_conf[i].n_rx_queue = rx_queues_per_lcore;
            for (uint32_t j = 0; j < lcore_conf[i].n_tx_queue; j++) {
                lcore_conf[i].tx_queue_list[j] = tx_queue_id;

                retval = rte_eth_tx_queue_setup(port, tx_queue_id, nb_txd,
                rte_eth_dev_socket_id(port), &txconf);
                if (retval < 0){
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_tx_queue_setup: err=%d, port=%u\n", retval, port);
                } 

                tx_queue_id++;
            }
            for (uint32_t j = 0; j < lcore_conf[i].n_rx_queue; j++) {
                lcore_conf[i].rx_queue_list[j] = rx_queue_id;
                
                retval = rte_eth_rx_queue_setup(port, rx_queue_id, nb_rxd,
                rte_eth_dev_socket_id(port), NULL, pktmbuf_pool[mbuf_id]);
                if (retval < 0) {
                    rte_exit(EXIT_FAILURE,
                        "rte_eth_rx_queue_setup: err=%d, port=%u\n", retval, port);
                }

                rx_queue_id++;
            }
            lcore_conf[i].port = dpdk_init_ctx->enabled_port;
            lcore_conf[i].lcore_type = RXTX_CORE;
        }
printf("%d core typr is %d", i, lcore_conf[i].lcore_type);
        mbuf_id++;

        std::cout << "init " << i <<  " core queue, ";
        std::cout << "rx queue_nb: " << lcore_conf[i].n_rx_queue << " ,from " << lcore_conf[i].rx_queue_list[0];
        std::cout << ", tx queue_nb: " << lcore_conf[i].n_tx_queue << " ,from " << lcore_conf[i].tx_queue_list[0] << std::endl;
    }

	/* Starting Ethernet port. 8< */
	retval = rte_eth_dev_start(port);
	/* >8 End of starting of ethernet port. */
	if (retval < 0)
		return retval;

	/* Display the port MAC address. */
	struct rte_ether_addr addr;
	retval = rte_eth_macaddr_get(port, &addr);
	if (retval != 0)
		return retval;

	printf("Port %u MAC: %02" PRIx8 " %02" PRIx8 " %02" PRIx8
			   " %02" PRIx8 " %02" PRIx8 " %02" PRIx8 "\n",
			port, RTE_ETHER_ADDR_BYTES(&addr));

	/* Enable RX in promiscuous mode for the Ethernet device. */
	retval = rte_eth_promiscuous_enable(port);
	/* End of setting RX port in promiscuous mode. */
	if (retval != 0)
		return retval;

	return 0;
}
/*
p: port_num,;
t: tx core num;
r: rx core num;
b: txrx core num;
m: fwd mode
    1 - every core support rx/tx
    2 - first nb_txcore cores support tx, while the other nb_rxcore support rx, then nb_txrxcore cores for rx/tx
*/
inline int parse_args(int argc, char ** argv, struct init_ctx *dpdk_init_ctx){
    /* Parse app-specific arguments. */
    static const char user_opts[] = "p:t:r:b:m:";
    int opt;

    while ((opt = getopt(argc, argv, user_opts)) != EOF) {
        switch (opt) {
        case 'p':
            if (optarg[0] == '\0') {
                rte_exit(EXIT_FAILURE, "Invalid port\n");
            }
            dpdk_init_ctx->enabled_port = strtoul(optarg, NULL, 10);
            break;
        case 't':
            dpdk_init_ctx->nb_txcore = strtoul(optarg, NULL, 10);
        break;
        case 'r':
            dpdk_init_ctx->nb_rxcore = strtoul(optarg, NULL, 10);
        break;
        case 'b':
            dpdk_init_ctx->nb_txrxcore = strtoul(optarg, NULL, 10);
        break;
        case 'm':
            dpdk_init_ctx->fwd_mod = strtoul(optarg, NULL, 10);
        break;
        default: rte_exit(EXIT_FAILURE, "Invalid arguments. Usage: -p [port] -t [nb_txcore] -r [nb_rxcore]\n");
            break;
        }
    }

    return 0;
}

uint32_t dpdk_init(int argc, char *argv[], struct init_ctx *ctx){
    int ret, res;

    uint32_t n_lcores = 0;
    unsigned enabled_port = ctx->enabled_port;

    /* Initialize the Environment Abstraction Layer (EAL). */
    ret = rte_eal_init(argc, argv);
    if (ret < 0) rte_exit(EXIT_FAILURE, "Error with EAL initialization\n"); 
    argc -= ret; argv += ret;

    /* parse self defined parameter */
    parse_args(argc, argv, ctx);

    /* Check that if number of ports satisfies requirement. */
    unsigned nb_ports = rte_eth_dev_count_avail();
    if (enabled_port >= nb_ports)
        rte_exit(EXIT_FAILURE, "Error: Specified port out-of-range\n");

    /* Initialize the ports. */
    if(ctx->fwd_mod == RXTX_BOTH){
        res = port_init(enabled_port, &n_lcores, ctx);
    }else if(ctx->fwd_mod == RXTX_SEPERATE){
        res = port_init_sep(enabled_port, &n_lcores, ctx);
    }else {
        rte_exit(EXIT_FAILURE, "mode not set\n");
    }
    if (res) rte_exit(EXIT_FAILURE, "Cannot init port %u\n", enabled_port);

    /* Calculate minimum TSC diff for returning signed packets */
    static uint64_t min_txintv = 15/*us*/;	// min cycles between 2 returned packets
    min_txintv *= rte_get_timer_hz() / US_PER_S;
    printf("TSC freq: %lu Hz\n", rte_get_timer_hz());

    /* Call lcore_main on the main core only. */
    printf("core_num: %d\n",n_lcores);

    return n_lcores;
}