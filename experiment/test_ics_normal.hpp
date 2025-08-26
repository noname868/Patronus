#pragma once

static const uint8_t ICS_NORMAL_DST_MAC[RTE_ETHER_ADDR_LEN] = { 0xf9, 0x2e, 0x25, 0x30, 0x68, 0x1e };
static const uint8_t ICS_NORMAL_SRC_MAC[RTE_ETHER_ADDR_LEN] = { 0x08, 0xc0, 0xeb, 0xde, 0x43, 0x8e };
// #define ICS_NORMAL_SRC_IP     "30.0.0.1"
#define ICS_NORMAL_SRC_IP_WITH_TIMESTAMP     "40.0.0.1"
// #define ICS_NORMAL_DST_IP     "10.0.0.1"

#define ICS_NORMAL_SRC_IP     "192.168.16.5"
#define ICS_NORMAL_DST_IP     "192.168.6.5"

// s7comm
#define ICS_NORMAL_SRC_PORT  0xC351
#define ICS_NORMAL_DST_PORT  0x01f6 // 0x01f6

// umas
// #define ICS_NORMAL_SRC_PORT     0x01f6
// #define ICS_NORMAL_DST_PORT     0xc351

// pccc
// #define ICS_NORMAL_SRC_PORT     0xD2A9
// #define ICS_NORMAL_DST_PORT     0xAF12

#define ICS_NORMAL_NEXT_PORT  IP_PROTO_TCP
#define ICS_NORMAL_HDR_LEN    (ETH_IPV4_HDR_LEN)

int ics_normal_test(struct thread_ctx *thread_ctx);
int hello_ics_normal_single_test(struct thread_ctx *thread_ctx);
int hello_ics_normal_test_throughput(struct thread_ctx *thread_ctx);
int hello_ics_normal_test_rtt(struct thread_ctx *thread_ctx);
int hello_ics_normal_test_casestudy(struct thread_ctx *thread_ctx);
int hello_ics_normal_test_rtt_casestudy(struct thread_ctx *thread_ctx);
