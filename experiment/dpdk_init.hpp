#pragma once

#include <stdint.h>

#define RX_QUEUE_PER_LCORE   1
#define TX_QUEUE_PER_LCORE   1

#define MAX_LCORES 72

#define BURST_SIZE 32
#define TX_BURST_SIZE 32
#define RX_BURST_SIZE BURST_SIZE

#define RX_CORE         1
#define TX_CORE         2
#define RXTX_CORE       3

struct lcore_configuration{
    uint32_t vid; // virtual core id
    uint32_t port; // one port
    uint32_t n_tx_queue;  // number of TX queues
    uint32_t tx_queue_list[TX_QUEUE_PER_LCORE]; // list of TX queues
    uint32_t n_rx_queue;  // number of RX queues
    uint32_t rx_queue_list[RX_QUEUE_PER_LCORE]; // list of RX queues
    uint16_t mbuf_poll_id[RX_QUEUE_PER_LCORE + TX_QUEUE_PER_LCORE]; //temporally using one 
    uint16_t lcore_type;
} __rte_cache_aligned;

struct init_ctx{
    struct lcore_configuration lcore_conf[MAX_LCORES];
    struct rte_mempool *pktmbuf_pool[(MAX_LCORES * RX_QUEUE_PER_LCORE)];
    unsigned enabled_port;
    uint32_t n_lcores;
    uint32_t nb_txcore;
    uint32_t nb_rxcore;
    uint32_t nb_txrxcore;
    unsigned fwd_mod;
};

uint32_t dpdk_init(int argc, char *argv[], struct init_ctx *ctx);