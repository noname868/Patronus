#include <cstdlib>
#include <cstring>
#include <string>
#include <iostream>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <iomanip>

#include <unistd.h>
#include <rte_lcore.h>
#include <rte_cycles.h>

#include "flowlog.hpp"

#include "pkt_gen.hpp"

int pkt_type;

uint64_t *processed_rtt_data[MAX_LCORES];
uint64_t processed_nb_tx[MAX_LCORES];

static inline int compare_uint64(const void *a, const void *b) {
    uint64_t arg1 = *(const uint64_t *)a;
    uint64_t arg2 = *(const uint64_t *)b;

    if (arg1 < arg2) return -1;
    if (arg1 > arg2) return 1;
    return 0;
}

//ascending
static inline double latency_quantile(uint64_t **ltc, double percentage, int pkt_type){
    uint64_t nb_tx = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;
        nb_tx += NB_RX(pkt_type, lcore_id);
    }

    uint64_t *rtt_cp = (uint64_t *)calloc(nb_tx, sizeof(uint64_t));
    uint64_t n = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;
        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core 

        for(int i = 0; i < nb_tx_pc; i++){
            rtt_cp[n] = ltc[lcore_id][i];
            n++;
        }
    }

    qsort(rtt_cp, nb_tx, sizeof(uint64_t), compare_uint64);

    uint64_t index = (uint64_t)(percentage * nb_tx);
    double quantile = (double)(rtt_cp[index] - 1);

    free(rtt_cp);
    
    return quantile;
}


static inline void remove_outlier(uint64_t **ltc, double rtt_1q, double rtt_99q, int pkt_type) {
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++) {
        if (!rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id); 
        processed_rtt_data[lcore_id] = (uint64_t *)calloc(nb_tx_pc, sizeof(uint64_t)); 

        int j = 0;
        for (int i = 0; i < nb_tx_pc; i++) {
            if (ltc[lcore_id][i] > rtt_1q && ltc[lcore_id][i] < rtt_99q) {
                processed_rtt_data[lcore_id][j] = ltc[lcore_id][i];
                j++;
            }
        }

        processed_nb_tx[lcore_id] = j;
    }
}



// wt: remove more than rtt_99q and less than rtt_1q
int rtt_data_process(uint32_t n_lcores, int pkt_type){

    double rtt_99q = latency_quantile(rtt, 0.99, pkt_type); // raw data

    double rtt_1q = latency_quantile(rtt, 0.01, pkt_type);

    remove_outlier(rtt, rtt_1q, rtt_99q, pkt_type);

    return 0;

}


