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

#define likely(x) __builtin_expect(!!(x), 1) 
#define unlikely(x) __builtin_expect(!!(x), 0)


#define LOG_SIZE (2 * 1024 * 1024 * MAX_RECORD_COUNT)//2M pps

struct flow_log {
    double tx_pps_t;  
    double tx_bps_t; 
    double rx_pps_t; 
    double rx_bps_t;
};


uint64_t tx_pkt_num[MAX_LCORES]; 
uint64_t rx_pkt_num[MAX_LCORES]; 
double tx_pps[MAX_LCORES]; // packet speed
double rx_pps[MAX_LCORES];
double tx_bps[MAX_LCORES]; // packet bit speed
double rx_bps[MAX_LCORES];

struct flow_log *flowlog_timeline[MAX_LCORES]; 

uint64_t *rtt[MAX_LCORES];

uint32_t *stage_time[MAX_LCORES][8];

uint64_t ***stage_diffs;


uint64_t nb_hairpin_rx[MAX_LCORES];
uint64_t nb_client_hello_rx[MAX_LCORES];
uint64_t nb_ics_normal_rx[MAX_LCORES];
uint64_t nb_encry_normal_rx[MAX_LCORES];
uint64_t nb_test1_rx[MAX_LCORES];
uint64_t nb_test2_rx[MAX_LCORES];
uint64_t nb_test3_rx[MAX_LCORES];
uint64_t nb_test4_rx[MAX_LCORES];
uint64_t nb_test5_rx[MAX_LCORES];

int flowlog_init(void){
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        if (unlikely(flowlog_timeline[lcore_id] != NULL)){
            rte_exit(EXIT_FAILURE, "flowlog memory already allocate in core %d.\n", lcore_id);
        }

        flowlog_timeline[lcore_id] = (struct flow_log *) calloc(MAX_RECORD_COUNT, sizeof(struct flow_log));
        if (unlikely(flowlog_timeline[lcore_id] == NULL)){
            rte_exit(EXIT_FAILURE, "flowlog memory allocate failed in core %d.\n", lcore_id);
        }
    }

    return 0;
}

int latencylog_init(void){
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        if (unlikely(rtt[lcore_id] != NULL)){
            rte_exit(EXIT_FAILURE, "rtt log memory already allocate in core %d.\n", lcore_id);
        }

        rtt[lcore_id] = (uint64_t *) calloc(LOG_SIZE, sizeof(uint64_t));
        if (unlikely(rtt[lcore_id] == NULL)){
            rte_exit(EXIT_FAILURE, "rtt log memory allocate failed in core %d.\n", lcore_id);
        }
    }

    return 0;
}


int stagetimelog_init(void){
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;
        for (int i = 0; i < 8; i++) {
            if (unlikely(stage_time[lcore_id][i] != NULL)){
                rte_exit(EXIT_FAILURE, "stage_time log memory already allocate in core %d.\n", lcore_id);
            }
            stage_time[lcore_id][i] = (uint32_t *) calloc(LOG_SIZE, sizeof(uint32_t));
            if (unlikely(stage_time[lcore_id][i] == NULL)){
                rte_exit(EXIT_FAILURE, "stage_time log memory allocate failed in core %d.\n", lcore_id);
            }
        } 
    }

    return 0;
}

int flowlog_update(struct flow_sta *sta, uint32_t lcore_id, uint64_t record_count){
    //save log
    uint64_t time_now = rte_rdtsc();
    double time_inter_temp=(double)(time_now-sta->time_last_print)/rte_get_timer_hz();
    if (time_inter_temp >= 1.0){
        // printf("interval is %lf\n", time_inter_temp);
        // uint64_t dtx, drx;
        // uint64_t dtxB, drxB;

        // dtx = sta->total_tx - sta->last_total_tx;
        // drx = sta->total_rx - sta->last_total_rx;
        // dtxB = sta->total_txB - sta->last_total_txB;
        // drxB = sta->total_rxB - sta->last_total_rxB;

        sta->time_last_print = time_now;
        // sta->last_total_tx = sta->total_tx;
        // sta->last_total_rx = sta->total_rx;
        // sta->last_total_txB = sta->total_txB;
        // sta->last_total_rxB = sta->total_rxB;
        // flowlog_timeline[lcore_id][record_count].tx_pps_t = (double)dtx/time_inter_temp;
        // flowlog_timeline[lcore_id][record_count].tx_bps_t = (double)dtxB*8/time_inter_temp;
        // flowlog_timeline[lcore_id][record_count].rx_pps_t = (double)drx/time_inter_temp;
        // flowlog_timeline[lcore_id][record_count].rx_bps_t = (double)drxB*8/time_inter_temp;
    
        // std::cerr << "core(" << lcore_id << ") | ";
        // std::cerr << "tx:" << dtx << " ,rx:" << drx;
        // std::cerr << " ,tpps(k):" << std::fixed << std::setprecision(2) << (flowlog_timeline[lcore_id][record_count].tx_pps_t)/1e3;
        // std::cerr << " ,tbps(M):" << std::fixed << std::setprecision(2) << (flowlog_timeline[lcore_id][record_count].tx_bps_t)/1e6;
        // std::cerr << " ,rpps(k):" << std::fixed << std::setprecision(2) << (flowlog_timeline[lcore_id][record_count].rx_pps_t)/1e3;
        // std::cerr << " ,rbps(M):" << std::fixed << std::setprecision(2) << (flowlog_timeline[lcore_id][record_count].rx_bps_t)/1e6 << std::endl;

        return 1;
    }
    return 0;
}

int flowlog_finish(struct flow_sta *sta, uint32_t lcore_id, uint64_t start_time, int pkt_type){
    double time_interval = (double)(rte_rdtsc() - start_time)/(double)rte_get_timer_hz();
    printf("lcoreID %d: run time: %lf.\n", lcore_id, time_interval);
    printf("lcoreID %d: Sent %ld pkts, received %ld pkts, TX: %lf pps, %lf bps, RX: %lf pps, %lf bps.\n", \
            lcore_id, sta->total_tx, sta->total_rx,
            (double)sta->total_tx/time_interval, (double)sta->total_txB*8/time_interval,
            (double)sta->total_rx/time_interval, (double)sta->total_rxB*8/time_interval);
    tx_pkt_num[lcore_id] = sta->total_tx;
    rx_pkt_num[lcore_id] = sta->total_rx;
// printf("tx_pkt_num = %ld\n", tx_pkt_num[lcore_id]);
// printf("rx_pkt_num = %ld\n", rx_pkt_num[lcore_id]);
    // NB_RX(pkt_type, lcore_id) = sta->total_rx;
    tx_pps[lcore_id] = (double)sta->total_tx/time_interval;
    tx_bps[lcore_id] = (double)sta->total_txB*8/time_interval;
    rx_pps[lcore_id] = (double)sta->total_rx/time_interval;
    rx_bps[lcore_id] = (double)sta->total_rxB*8/time_interval;

    return 0;
}

int flowlog_print(struct timeval timetag, uint32_t n_lcores, int pkt_type){
    uint64_t total_tx_pkt_num = 0, total_rx_pkt_num = 0;
    double total_tx_pps = 0.0, total_tx_bps = 0.0;
    double total_rx_pps = 0.0, total_rx_bps = 0.0;

    FILE *fp;
    if (unlikely(access(THROUGHPUT_FILE, 0) != 0)){
        fp = fopen(THROUGHPUT_FILE, "a+");
        if(unlikely(fp == NULL)){
            printf("Cannot open file %s\n", THROUGHPUT_FILE);
            return -1;
        }
        fprintf(fp, "core,timestamp,flow_num,pkt_len,send_pkts,rcv_pkts,send_pps(M),send_bps(M),rcv_pps(M),rcv_bps(M)\r\n");
    }else{
        fp = fopen(THROUGHPUT_FILE, "a+");
    }
    
    for(int i = 0; i < MAX_LCORES; i++){
        total_tx_pkt_num += tx_pkt_num[i];
        total_rx_pkt_num += rx_pkt_num[i];
        // total_rx_pkt_num += NB_RX(pkt_type, i);
// std::cout << "rx_pkt_num: " << rx_pkt_num[i] << std::endl;

// std::cout << "NB_pkt_num: " << NB_RX(ENCRY_TEST_2_TYPE, i) << std::endl;
        total_tx_pps += tx_pps[i];
        total_tx_bps += tx_bps[i];
        total_rx_pps += rx_pps[i];
        total_rx_bps += rx_bps[i];
    }

    fprintf(fp, "%d,%ld,%d,%d,%ld,%ld,%lf,%lf,%lf,%lf\r\n", \
            n_lcores, timetag.tv_sec, FLOW_NUM, PKT_LEN, total_tx_pkt_num, total_rx_pkt_num, (total_tx_pps/1024/1024), (total_tx_bps/1024/1024), (total_rx_pps/1024/1024), (total_rx_bps/1024/1024));
    fclose(fp);

    printf("Total Sent %ld pkts, received %ld pkts, TX(M): %lf pps, %lf bps, RX(M): %lf pps, %lf bps.\n", \
            total_tx_pkt_num, total_rx_pkt_num, (total_tx_pps/1024/1024), (total_tx_bps/1024/1024), (total_rx_pps/1024/1024), (total_rx_bps/1024/1024));

    if (unlikely(access(THROUGHPUT_TIME_FILE, 0) != 0)){
        fp = fopen(THROUGHPUT_TIME_FILE, "a+");
        if(unlikely(fp == NULL)){
            printf("Cannot open file %s\n", THROUGHPUT_TIME_FILE);
            return -1;
        }
        fprintf(fp, "core,timestamp,flow_num,pkt_len,time,send_pps,send_bps,rcv_pps,rcv_bps\r\n");
    }else{
        fp = fopen(THROUGHPUT_TIME_FILE, "a+");
    }
    for (int i = 0; i < MAX_RECORD_COUNT; i++){
        double tx_pps_p = 0, tx_bps_p = 0;
        for (int j = 0;j < MAX_LCORES; j++){
            if(rte_lcore_is_enabled(j)) {
                tx_pps_p += flowlog_timeline[j][i].tx_pps_t;
                tx_bps_p += flowlog_timeline[j][i].tx_pps_t;
            }
        }
        fprintf(fp, "%d,%ld,%d,%d,%d,%lf,%lf,0,0\r\n", \
                n_lcores, timetag.tv_sec, FLOW_NUM, PKT_LEN, i, tx_pps_p, tx_bps_p);
    }
    fclose(fp);

    for (int i = 0; i < MAX_LCORES; i++){
        if(rte_lcore_is_enabled(i)) {
            free(flowlog_timeline[i]);
        }
    }

    return 0;
}

double latency_avg(uint64_t **ltc, int pkt_type, double prequency){
    uint64_t ltc_sum = 0;
    uint64_t nb_tx = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core
        for(int i = 0; i < nb_tx_pc; i++){
            ltc_sum += ltc[lcore_id][i];
        }
        nb_tx += nb_tx_pc;
    }

    return (double)(ltc_sum)/(nb_tx * prequency);  // FPGA_FREQ
}

void print_99(uint64_t **ltc, int pkt_type, double num){
    uint64_t ltc_sum = 0;
    uint64_t nb_tx = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core
        for(int i = 0; i < nb_tx_pc; i++){
            if(ltc[lcore_id][i] > num){
                printf("ltc[%d][%d] is %ld\n",lcore_id, i, ltc[lcore_id][i]);
            }
        }
    }
}

double latency_var(uint64_t **ltc, double mean, int pkt_type, double prequency){
    uint64_t ltcvar_sum = 0;
    uint64_t nb_tx = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core
        for(int i = 0; i < nb_tx_pc; i++){
// printf("ltc[%d][%d] = %ld\n", lcore_id, i, ltc[lcore_id][i]);
            double diff = (ltc[lcore_id][i]/prequency) * 1000 * 1000 - mean;
            ltcvar_sum += diff * diff;
        }
        nb_tx += nb_tx_pc;
    }
    return (double)(ltcvar_sum)/(nb_tx);
    // return (double)(ltcvar_sum)/(nb_tx * prequency);
}


double latency_min(uint64_t **ltc, int pkt_type, double prequency){
    uint64_t ltc_min = 0xffffffffffffffff;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core
        for(int i = 0; i < nb_tx_pc; i++){
            if(rtt[lcore_id][i] < ltc_min){
                ltc_min = rtt[lcore_id][i];
            }
        }
    }

    return (double)(ltc_min)/(prequency);
}

double latency_max(uint64_t **ltc, int pkt_type, double prequency){
    uint64_t ltc_max = 0;
    for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++){
        if(! rte_lcore_is_enabled(lcore_id)) continue;

        uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);//nb tx per core
        for(int i = 0; i < nb_tx_pc; i++){
            if(rtt[lcore_id][i] > ltc_max){
                ltc_max = rtt[lcore_id][i];
            }
        }
    }
    return (double)(ltc_max)/(prequency);
}

int compare_uint64(const void *a, const void *b) {
    uint64_t arg1 = *(const uint64_t *)a;
    uint64_t arg2 = *(const uint64_t *)b;

    if (arg1 < arg2) return -1;
    if (arg1 > arg2) return 1;
    return 0;
}

//ascending
double latency_quantile(uint64_t **ltc, double percentage, int pkt_type, double prequency){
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
    uint64_t index = (uint64_t)(percentage * nb_tx - 1);
    double quantile = (double)(rtt_cp[index])/(prequency);

    free(rtt_cp);
    
    return quantile;
}



// Calculations between stages
void collect_stage_diffs(int pkt_type) {
    uint64_t nb_tx = 0;

    stage_diffs = (uint64_t ***) calloc(7, sizeof(uint64_t **));  

    for (int i = 0; i < 7; i++) {
        stage_diffs[i] = (uint64_t **) calloc(MAX_LCORES, sizeof(uint64_t *));  
        for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++) {
            stage_diffs[i][lcore_id] = (uint64_t *) calloc(LOG_SIZE, sizeof(uint64_t));
        }
    }

    int n = 0;
    for (int i = 0; i < 7; i++) {  
        for (int lcore_id = 0; lcore_id < MAX_LCORES; lcore_id++) { 
            if (!rte_lcore_is_enabled(lcore_id)) continue;
                uint64_t nb_tx_pc = NB_RX(pkt_type, lcore_id);  

            for (int w = 0; w < nb_tx_pc; w++) {  
                if (n == 7) {
                    return;  
                }

                uint64_t time_curr = stage_time[lcore_id][i][w];    
                uint64_t time_next = stage_time[lcore_id][i + 1][w]; 

                if (time_next >= time_curr) {
                    stage_diffs[n][lcore_id][w] = time_next - time_curr;  
                } else {
                    stage_diffs[n][lcore_id][w] = ((uint64_t)1 << 32) + time_curr - time_next;
                }
            }
        }
        n++;  
    }

}


int compare_double(const void *a, const void *b) {
    if (*(double *)a < *(double *)b) return -1;
    if (*(double *)a > *(double *)b) return 1;
    return 0;
}


int rtt_print(struct timeval timetag, uint32_t n_lcores, int pkt_type){
    FILE *fp;
    if (unlikely(access(RTT_FILE, 0) != 0)){
        fp = fopen(RTT_FILE, "a+");
        if(unlikely(fp == NULL)){
            printf("Cannot open file %s\n", RTT_FILE);
            return -1;
        }
        fprintf(fp, "type,core,timestamp,rtt_avg,rtt_var,rtt_min,rtt_max,rtt_99q,rtt_90q,rtt_70q,rtt_50q,rtt_30q,rtt_10q\r\n");
    }else{
        fp = fopen(RTT_FILE, "a+");
    }

    double rtt_avg = latency_avg(rtt, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_var = latency_var(rtt, rtt_avg, pkt_type, rte_get_timer_hz()); //* 1000 * 1000; // rtt_avg / 1000 / 1000, 
    double rtt_min = latency_min(rtt, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_max = latency_max(rtt, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_99q = latency_quantile(rtt, 0.99, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    // wt: remove upper rtt_99q
    // print_99(rtt, pkt_type, rtt_99q * rte_get_timer_hz()/1000/1000);
    double rtt_90q = latency_quantile(rtt, 0.90, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_70q = latency_quantile(rtt, 0.70, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_50q = latency_quantile(rtt, 0.50, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_30q = latency_quantile(rtt, 0.30, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    double rtt_10q = latency_quantile(rtt, 0.10, pkt_type, rte_get_timer_hz()) * 1000 * 1000;
    
    fprintf(fp, "%s,%d,%ld,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f\r\n", \
    "rtt", n_lcores, timetag.tv_sec, \
    rtt_avg, rtt_var, rtt_min, rtt_max, rtt_99q, rtt_90q, rtt_70q, rtt_50q, rtt_30q, rtt_10q);


    printf("RTT LOG(us):  rtt_avg: %f(us), rtt_var: %f(us), rtt_min: %f(us), rtt_max: %f(us).\n", \
        rtt_avg, rtt_var, rtt_min, rtt_max);

    for (int i = 0; i < MAX_LCORES; i++){
        if(rte_lcore_is_enabled(i)) {
            free(rtt[i]);
        }
    }

    return 0;

}


int stage_diffs_print(struct timeval timetag, uint32_t n_lcores, int pkt_type){
    FILE *fp;
    if (unlikely(access(STAGE_DIFFS_FILE, 0) != 0)){
        fp = fopen(STAGE_DIFFS_FILE, "a+");
        if(unlikely(fp == NULL)){
            printf("Cannot open file %s\n", STAGE_DIFFS_FILE);
            return -1;
        }
        fprintf(fp, "type,core,timestamp,stage_diffs_avg,stage_diffs_var,stage_diffs_min,stage_diffs_max,stage_diffs_99q,stage_diffs_90q,stage_diffs_70q,stage_diffs_50q,stage_diffs_30q,stage_diffs_10q\r\n");
    }else{
        fp = fopen(STAGE_DIFFS_FILE, "a+");
    }

    
    for( int i = 0; i < 7 ; i++){
        for( int j = 0; j < MAX_LCORES ; j++){
            uint64_t nb_tx_pc = NB_RX(pkt_type, j);
        }
    }


    for( int i = 0; i < 7 ; i++){
        double stage_diffs_avg = latency_avg(stage_diffs[i], pkt_type, FPGA_FREQ) * 1000 * 1000; // The unit is us
// printf("for compute, stage_diffs_avg[%d] = %f\n", i, stage_diffs_avg) * 1000 * 1000;
        double stage_diffs_var = latency_var(stage_diffs[i], stage_diffs_avg, pkt_type, FPGA_FREQ); // * 1000 * 1000; // stage_diffs_avg / 1000 / 1000, 
        double stage_diffs_min = latency_min(stage_diffs[i], pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_max = latency_max(stage_diffs[i], pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_99q = latency_quantile(stage_diffs[i], 0.99, pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_90q = latency_quantile(stage_diffs[i], 0.90, pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_70q = latency_quantile(stage_diffs[i], 0.70, pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_50q = latency_quantile(stage_diffs[i], 0.50, pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_30q = latency_quantile(stage_diffs[i], 0.30, pkt_type, FPGA_FREQ) * 1000 * 1000;
        double stage_diffs_10q = latency_quantile(stage_diffs[i], 0.10, pkt_type, FPGA_FREQ) * 1000 * 1000;
        
        fprintf(fp, "%s,%d,%ld,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f\r\n", \
                    "stage_diffs", n_lcores, timetag.tv_sec, \
                    stage_diffs_avg, stage_diffs_var, stage_diffs_min, 
                    stage_diffs_max, stage_diffs_99q, stage_diffs_90q, 
                    stage_diffs_70q, stage_diffs_50q, stage_diffs_30q, 
                    stage_diffs_10q);
    }
    fprintf(fp, "\n");

    for (int i = 0; i < MAX_LCORES; i++){
        if(rte_lcore_is_enabled(i)) {
            for( int j = 0; j < 8; j++){
                free(stage_time[i][j]);
            }
        }
    }
    free(stage_diffs);
    printf("finish stage_diffs_print flowlog print\n");

    return 0;
    
}


int latencylog_print(struct timeval timetag, uint32_t n_lcores, int pkt_type){

    rtt_print(timetag, n_lcores, pkt_type);

    //printf("test1:1\n");

    // collect_stage_diffs(pkt_type);
    
    //printf("test1:2\n");

    // stage_diffs_print(timetag, n_lcores, pkt_type);

    //printf("test1:3\n");


    return 0;
}