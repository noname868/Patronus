#include <iostream>
#include <cstdlib>
#include <string>
#include <xxhash.h>
#include <fcntl.h>       // for open(), O_RDWR, O_CREAT, O_TRUNC, O_SYNC
#include <unistd.h>      // for write(), close()
#include <stdio.h>       // for fprintf(), stderr
#include <stdint.h>      // for uint64_t
#include <sys/types.h>   // for ssize_t
#include <fstream>
#include <cstdlib>
#include <chrono>
#include <bitset>

#include "ap_int.h"
#include <xxhash.h>
#include "hls_utils.hpp"

using hls::stream;

typedef ap_uint<60> tblkey_t;
typedef ap_uint<24> tblbid_t;

#define NULL_TBID   (0xFFFFFFUL)

typedef ap_uint<23> tbladdr_t;  // 2^23=8M lines
typedef ap_uint<64> xxhash_t;

struct TableRecord {
    tblkey_t key;
    tblbid_t vptr;
    bool valid;
};

struct TableLine {
    tblkey_t key_0, key_1, key_2;
    tblbid_t vptr_0, vptr_1, vptr_2;
    ap_uint<3> valid;
    TableLine () { unpack(0); }
    TableLine (ap_uint<256> buf) { unpack(buf); }
    void unpack (ap_uint<256> buf) {
        key_0 = buf(59, 0); key_1 = buf(119, 60); key_2 = buf(179, 120);
        vptr_0 = buf(203, 180); vptr_1 = buf(227, 204); vptr_2 = buf(251, 228);
        valid = buf(254, 252);
    }
    ap_uint<256> pack () const {
        ap_uint<256> buf;
        buf(59, 0) = key_0; buf(119, 60) = key_1; buf(179, 120) = key_2;
        buf(203, 180) = vptr_0; buf(227, 204) = vptr_1; buf(251, 228) = vptr_2;
        buf(254, 252) = valid;
        return buf;
    }
    TableRecord get (short col) const {
        switch (col) {  // Not using array to prevent HLS from bram inference
        case 0: return TableRecord{.key=key_0, .vptr=vptr_0, .valid=valid.get_bit(0)};
        case 1: return TableRecord{.key=key_1, .vptr=vptr_1, .valid=valid.get_bit(1)};
        case 2: return TableRecord{.key=key_2, .vptr=vptr_2, .valid=valid.get_bit(2)};
        default: return TableRecord();
        }
    }
    void set (short col, TableRecord tr) {
        switch (col) {  // Not using array to prevent HLS from bram inference
        case 0: key_0 = tr.key; vptr_0 = tr.vptr; valid.set_bit(0, tr.valid); break;
        case 1: key_1 = tr.key; vptr_1 = tr.vptr; valid.set_bit(1, tr.valid); break;
        case 2: key_2 = tr.key; vptr_2 = tr.vptr; valid.set_bit(2, tr.valid); break;
        default: break;
        }
    }
};

template <int DL>
inline xxhash_t xxhash_bufptr (const char *data, unsigned int seed)
{
    XXH64_hash_t hchk = XXH64(data, DL, seed);// requires xxHash
    xxhash_t hv = hchk;
    return hv;
}

template <int DBW>
inline xxhash_t xxhash_ap_uint (ap_uint<DBW> data, unsigned int seed = 0x34567890)
{
    constexpr int NU64 = (DBW-1)/64 + 1;
    uint64_t dints[NU64];
    for (int i = 0; i < NU64 - 1; i++) {
        #pragma HLS unroll
        dints[i] = data(i*64+63, i*64);
    }

    dints[NU64 - 1] = data(DBW - 1, (NU64 - 1) * 64);
    auto hv = xxhash_bufptr<NU64*8> ((char *)dints, seed);
    return hv;
}

void CuckooTableL60 (
    stream<tblkey_t> &lup_key,
    stream<tblbid_t> &buf_id,
    ap_uint<256>     *mem
) {

    if (lup_key.empty()) return;
    auto k = lup_key.read();
    // std::cout << std::hex << "key: " << k << std::endl;

    // Hashing
    xxhash_t h = xxhash_ap_uint<60>(k);
    tbladdr_t ha[3];
    ha[0] = h(22, 0), ha[1] = h(42, 20), ha[2] = h(63, 41);
    std::cout << std::hex << "hash: " << h << std::endl;
    std::cout << std::hex << "hash1: " << ha[0] << std::endl;
    std::cout << std::hex << "hash2: " << ha[1] << std::endl;
    std::cout << std::hex << "hash3: " << ha[2] << std::endl;
    std::cout << "hash: "  << std::bitset<64>(h) << std::endl;
    std::cout << "hash1: " << std::bitset<23>(ha[0]) << std::endl;
    std::cout << "hash2: " << std::bitset<23>(ha[1]) << std::endl;
    std::cout << "hash3: " << std::bitset<23>(ha[2]) << std::endl;

    bool found = false;
    tblbid_t bid = 0;

    for (int i = 0; i < 3; i++) {
        TableLine tl(mem[ha[i]]);
        TableRecord tr = tl.get(i);
        if (!found && tr.key == k && tr.valid) {
            bid = tr.vptr;
            found = true;
        }
    }

    // Responding
    if (found) buf_id.write(bid);
    else buf_id.write(NULL_TBID);
}

int main ()
{
    stream<tblkey_t> tb_lukey;
    stream<tblbid_t> tb_lures;

    ap_uint<256> *memory;
    constexpr size_t n_tbl_lines = 1 << 23;
    memory = (ap_uint<256> *)malloc(n_tbl_lines * 32);
    for (int i = 0; i < n_tbl_lines; i++)
        memory[i] = ap_uint<256>(0);
    
    // printf("insert 123\n");
    // tb_lukey.write(123);
    // CuckooTableL60(tb_lukey, tb_lures, memory);
    printf("insert 0x082000026\n");
    tb_lukey.write(0x082000026);
    CuckooTableL60(tb_lukey, tb_lures, memory);

    auto rbid = tb_lures.read();
    std::cout << std::hex << rbid << std::endl;

    return 0;
}
