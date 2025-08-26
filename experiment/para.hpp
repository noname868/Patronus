#pragma once
// #define SRC_IP_NUM 1000
// #define DST_IP_NUM 1429
// #define FLOW_NUM 100

// app function
#define FLOWLOG_ENABLE

// #define TRACE_TEST
// #define TRACE_FILE  "test_input_trace/mac_signal.trace"
// #define TRACE_FILE  "test_input_trace/arp.trace"
#define TRACE_FILE  "test_input_trace/client_hello.trace"
// #define TRACE_FILE  "test_input_trace/encry_test1.trace"
// #define TRACE_FILE  "test_input_trace/S7comm_1.trace"

// #define CLIENT_HELLO_TEST
// #define ICS_NORMAL_TEST
// #define ICS_NORMAL_TEST_CASESTUDY
#define ENCRY_NORMAL_TEST
// #define THROUGHPUT_VERSION_FROM_DAT
// #define ENCRY_TEST_1
// #define ENCRY_TEST_2
// #define ENCRY_TEST_3
// #define ENCRY_TEST_4
// #define ENCRY_TEST_5
// #define ENCRY_TEST_6
// #define HAIRPIN_TEST


#define FLOW_NUM 10

#define MEMORY_KEY_COUNTER 9

#define FLOW_SIZE 1000
#define PKTS_NUM (FLOW_SIZE*FLOW_NUM)

#define PKT_LEN 64
#define MAX_RECORD_COUNT 5
#define PROGRAM "pkt_test"
#define TPUT_PFX ".."
#define PAYLOAD_LEN 512
#define FPGA_FREQ (150 * 1024 * 1024)


// different version for test
// #define THROUGHPUT_VERSION
#define RTT_VERSION

#define MAX_TXRX_GAP 64


// #define THROUGHPUT_FILE TPUT_PFX "/lab_results/" PROGRAM "/throughput.csv"
// #define THROUGHPUT_TIME_FILE TPUT_PFX "/lab_results/" PROGRAM "/throughput_time.csv"
// #define RTT_FILE TPUT_PFX "/lab_results/" PROGRAM "/rtt.csv"

// #define THROUGHPUT_FILE TPUT_PFX "/lab_results/" PROGRAM "/throughput.csv"
// #define THROUGHPUT_TIME_FILE TPUT_PFX "/lab_results/" PROGRAM "/throughput_time.csv"

#define THROUGHPUT_FILE "/home/wt/icsa-hw/pkt_test/lab_results/throughput/throughput.csv"
#define THROUGHPUT_TIME_FILE "/home/wt/icsa-hw/pkt_test/lab_results/throughput/throughput_time.csv"
#define RTT_FILE "/home/wt/icsa-hw/pkt_test/lab_results/rtt/rtt.csv"
#define STAGE_DIFFS_FILE "/home/wt/icsa-hw/pkt_test/lab_results/stage_diffs/stage_diffs.csv"

#define MAX_LCORES 72 
