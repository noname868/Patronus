#pragma once

#include <rte_mbuf.h>
#include <rte_ether.h>

#include "dpdk_init.hpp"
#include "hashtable.hpp"

extern volatile bool force_quit;

struct thread_ctx{
    struct rte_mempool **mbuf_pool;
    struct lcore_configuration *lconf;
    struct rte_ether_addr eth_dev;
    uint32_t lcore_id;
    uint32_t lcore_nb;
    uint32_t nb_txcore;
    uint32_t nb_rxcore;
    uint32_t nb_txrxcore;
    HashTable *flow_ht;    
};