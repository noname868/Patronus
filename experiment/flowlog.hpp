#pragma once
#include "para.hpp"

struct flow_sta {
    uint64_t total_tx;
    uint64_t total_rx;
    uint64_t total_txB;
    uint64_t total_rxB;
    uint64_t last_total_tx;
    uint64_t last_total_rx;
    uint64_t last_total_txB;
    uint64_t last_total_rxB;   
    uint64_t time_last_print;
};

extern uint64_t *rtt[MAX_LCORES];
extern uint32_t *stage_time[MAX_LCORES][8];
extern uint64_t *processed_rtt_data[MAX_LCORES];
extern uint64_t processed_nb_tx[MAX_LCORES];

extern uint64_t nb_hairpin_rx[MAX_LCORES];
extern uint64_t nb_client_hello_rx[MAX_LCORES];
extern uint64_t nb_ics_normal_rx[MAX_LCORES];
extern uint64_t nb_encry_normal_rx[MAX_LCORES];
extern uint64_t nb_test1_rx[MAX_LCORES];
extern uint64_t nb_test2_rx[MAX_LCORES];
extern uint64_t nb_test3_rx[MAX_LCORES];
extern uint64_t nb_test4_rx[MAX_LCORES];
extern uint64_t nb_test5_rx[MAX_LCORES];


int flowlog_init(void);
int flowlog_finish(struct flow_sta *sta, uint32_t lcore_id, uint64_t start_time, int pkt_type);
int flowlog_print(struct timeval timetag, uint32_t n_lcores, int pkt_type);
int flowlog_update(struct flow_sta *sta, uint32_t lcore_id, uint64_t record_count);

int latencylog_init(void);
int latencylog_print(struct timeval timetag, uint32_t n_lcores, int pkt_type);

int stagetimelog_init(void);

int rtt_data_process(uint32_t n_lcores, int pkt_type);

