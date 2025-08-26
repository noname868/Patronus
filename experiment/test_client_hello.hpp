#pragma once

#include <rte_ether.h>

#include "de_encrypt.hpp"
#include "hashtable.hpp"

#define PERMISSION_LEN 64

#define ENCRY_HELLO_HDR_LEN (EH_PROTO_TYPE_LEN + EH_FLOWID_LEN + EH_PUBLIC_KEY_LEN + EH_PERMISSION_LEN)

static const uint8_t HELLO_DST_MAC[RTE_ETHER_ADDR_LEN] = { 0xf9, 0x2e, 0x25, 0x30, 0x68, 0x1e };
static const uint8_t HELLO_SRC_MAC[RTE_ETHER_ADDR_LEN] = { 0x08, 0xc0, 0xeb, 0xde, 0x43, 0x8e };
// #define HELLO_SRC_IP     "192.168.204.3"
// #define HELLO_DST_IP     "192.168.204.2"
#define HELLO_SRC_IP     "10.0.0.6"
#define HELLO_DST_IP     "30.0.0.6"
#define HELLO_SRC_PORT   0xc350
#define HELLO_DST_PORT   0x0066
#define HELLO_NEXT_PORT  IP_PROTO_ENCRYPT
#define HELLO_HDR_LEN    (ETH_IPV4_HDR_LEN + ENCRY_HELLO_HDR_LEN)

int one_link_start(
    HashTable *ht, 
    struct header_info *hdr, 
    struct meta_info *meta, 
    struct thread_ctx *thread_ctx
);

void link_start_test(struct thread_ctx *thread_ctx);

void all_link_start_init(void);

void all_link_start(
    struct header_info *ch_hdr,
    struct header_info *in_hdr,
    struct meta_info *in_meta,
    struct thread_ctx *thread_ctx,
    int pkt_type
);

int client_hello_test_rtt(struct thread_ctx *thread_ctx);
int client_hello_test_throughput(struct thread_ctx *thread_ctx);
struct rte_mbuf *make_client_hello_pkt(
    struct rte_mempool *mbuf_pool, struct header_info *hdr, struct meta_info *meta
);