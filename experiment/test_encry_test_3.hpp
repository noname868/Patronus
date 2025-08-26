#pragma once

#define ENCRY_TEST_3_LEN ENCRY_TEST_LEN

static const uint8_t ENCRY_TEST_3_DST_MAC[RTE_ETHER_ADDR_LEN] = { 0xf9, 0x2e, 0x25, 0x30, 0x68, 0x1e };
static const uint8_t ENCRY_TEST_3_SRC_MAC[RTE_ETHER_ADDR_LEN] = { 0x08, 0xc0, 0xeb, 0xde, 0x43, 0x8e };
#define ENCRY_TEST_3_SRC_IP     "192.168.204.3"
#define ENCRY_TEST_3_DST_IP     "192.168.204.2"
#define ENCRY_TEST_3_SRC_PORT   0xc350
#define ENCRY_TEST_3_DST_PORT    0x0066
#define ENCRY_TEST_3_NEXT_PORT  IP_PROTO_ENCRYPT

int encry_test_3_rtt(struct thread_ctx *thread_ctx);
int encry_test_3_throughput(struct thread_ctx *thread_ctx);
int encry_test_3_single(struct thread_ctx *thread_ctx);
