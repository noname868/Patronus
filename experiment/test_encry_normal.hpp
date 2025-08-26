#pragma once

#define EH_PROTO_TYPE_LEN 1
#define EH_FLOWID_LEN 16
#define EH_PUBLIC_KEY_LEN PUBLIC_KEY_LEN
#define EH_PERMISSION_LEN PERMISSION_LEN

static const uint8_t ENCRY_NORMAL_DST_MAC[RTE_ETHER_ADDR_LEN] = { 0xf9, 0x2e, 0x25, 0x30, 0x68, 0x1e };
static const uint8_t ENCRY_NORMAL_SRC_MAC[RTE_ETHER_ADDR_LEN] = { 0x08, 0xc0, 0xeb, 0xde, 0x43, 0x8e };
#define ENCRY_NORMAL_SRC_IP     "192.168.204.3"
#define ENCRY_NORMAL_DST_IP     "192.168.204.2"

// #define ENCRY_NORMAL_SRC_PORT   0x01f6
// #define ENCRY_NORMAL_DST_PORT    0xc351

// s7comm
// #define ENCRY_NORMAL_SRC_PORT  0xc350
// #define ENCRY_NORMAL_DST_PORT  0x0066

// umas
// #define ENCRY_NORMAL_SRC_PORT     0x01f6
// #define ENCRY_NORMAL_DST_PORT     0xc351

// pccc
// #define ENCRY_NORMAL_SRC_PORT     0xD2A9
// #define ENCRY_NORMAL_DST_PORT     0xAF12

// hcfa
#define ENCRY_NORMAL_SRC_PORT     0x2580
#define ENCRY_NORMAL_DST_PORT     0x2580

#define ENCRY_NORMAL_NEXT_PORT  IP_PROTO_ENCRYPT
#define ENCRY_NORMAL_LEN_WITH_TIMESTAMP 128
#define BLANK_LEN 35

int encry_normal_test(struct thread_ctx *thread_ctx);
int hello_encry_normal_single_test(struct thread_ctx *thread_ctx);
int hello_encry_normal_test_throughput(struct thread_ctx *thread_ctx);
int hello_encry_normal_test_rtt(struct thread_ctx *thread_ctx);
int hello_encry_normal_test_throughput_from_dat(struct thread_ctx *thread_ctx);



