#include <fcntl.h>       // for open(), O_RDWR, O_CREAT, O_TRUNC, O_SYNC
#include <unistd.h>      // for write(), close()
#include <stdio.h>       // for fprintf(), stderr
#include <stdint.h>      // for uint64_t
#include <sys/types.h>   // for ssize_t
#include <fstream>
#include <cstdlib>
#include <chrono>
#include <bitset>
#include <algorithm>
#include <random>
#include <vector>

#include "hls_utils.hpp"
#include <xxhash.h>
#include "para.hpp"

#define CSV_PATH "128bit_random_array.csv"

#define TB_NUM (1 << 20)

typedef ap_uint<128> cuckoo_hash_t;
typedef ap_uint<32> cuckoo_ptr_t;
typedef ap_uint<20> cuckoo_bin_addr_t;
typedef ap_uint<HT128_VALUE_BYTE * 8> value_pack;
typedef ap_uint<512> half_key_pack;

struct cuckoo_record_t {
    cuckoo_hash_t key;
    cuckoo_ptr_t  vptr;
    bool sticky, dirty, valid;
    ap_uint<4> priority;
};

struct cuckoo_rec512_t {
    ap_uint<128*3> keys;
    ap_uint<32*3> vptrs;
    ap_uint<24> state_vec3;
};

ap_uint<256> * dram;
value_pack *values;

int buffer_init(void){
    //initialize ket set
    dram = (ap_uint<256> *)calloc(TB_NUM * 4, sizeof(ap_uint<256>));
    if(dram == NULL){
        std::cerr << "Error: fail in malloc keys cache" << std::endl;
        return -1;
    }

    //initialize value set
    values = (value_pack *)calloc(HT128_MAX_ENTRY_NUM, sizeof(value_pack));
    if(values == NULL){
        std::cerr << "Error: fail in malloc values cache" << std::endl;
        return -1;
    }

    return 0;
}

inline cuckoo_hash_t calc_addr_hash (cuckoo_hash_t orig_hash)
{
    #pragma HLS inline
    // XOR the reverse to shovel off hash structure, if any
    auto h = orig_hash;             /****** THIS IS THE ORIGINAL KEY ******/
    h.reverse().lrotate(17);
    auto ha = orig_hash + 7223;
    h ^= (cuckoo_hash_t)ha;
    // We can use some bits to do keyspace striding
    // For now we just fold the unused bits to 6*20=120 bits
    h ^= h(127, 120);
    h(127, 120) = 0;
    return h;
}

inline cuckoo_bin_addr_t get_bin_of_table (cuckoo_hash_t hash, int t)
{
    return hash(20 * t + 19, 20 * t);
}

inline cuckoo_record_t get_record_from_rec512 (cuckoo_rec512_t rec3, int t)
{
    cuckoo_record_t rec;
    t = t >= 3 ? t - 3 : t;
    rec.key = rec3.keys(127 + t * 128, t * 128);    //rec3.key[t];
    rec.vptr = rec3.vptrs(31 + t * 32, t * 32);     //rec3.vptr[t];
    ap_uint<8> svec = rec3.state_vec3(t * 8 + 7, t * 8);
    rec.priority = svec(7, 4);
    rec.sticky = svec.get_bit(2);
    rec.dirty = svec.get_bit(1);
    rec.valid = svec.get_bit(0);
    return rec;
}

inline cuckoo_rec512_t get_rec512_from_raw (ap_uint<512> raw)
{
    cuckoo_rec512_t ret;
    ret.keys = raw(383, 0);
    ret.vptrs = raw(479, 384);
    ret.state_vec3 = raw(511, 488);
    return ret;
}

inline cuckoo_record_t get_record_from_table(ap_uint<256> *dram, cuckoo_hash_t hash, int t, uint64_t &tbl_addr_ofs){
    ap_uint<32> hash_t = get_bin_of_table(hash, t);
    tbl_addr_ofs = hash_t * 4 + (t >= 3 ? 2 : 0);
    ap_uint<512> half_bin_raw = 0;
    half_bin_raw(511, 256) = dram[tbl_addr_ofs];
    half_bin_raw(255, 0) = dram[tbl_addr_ofs + 1];
    cuckoo_rec512_t rec3_tgt = get_rec512_from_raw(half_bin_raw);
    cuckoo_record_t rec_tgt = get_record_from_rec512(rec3_tgt, t);

    return rec_tgt;
}

inline int update_record_to_rec512 (cuckoo_rec512_t &rec3, const cuckoo_record_t rec, int t)
{
    t = t >= 3 ? t - 3 : t;
    rec3.keys(127 + t * 128, t * 128) = rec.key;    //rec3.key[t];
    rec3.vptrs(31 + t * 32, t * 32) = rec.vptr;     //rec3.vptr[t];
    rec3.state_vec3.set_bit(t * 8, rec.valid);
    rec3.state_vec3.set_bit(t * 8 + 1, rec.dirty);
    rec3.state_vec3.set_bit(t * 8 + 2, rec.sticky);
    rec3.state_vec3(t * 8 + 7, t * 8 + 4) = rec.priority;
    return 0;
}

inline ap_uint<512> set_rec512_to_raw (cuckoo_rec512_t rec3)
{
    ap_uint<512> raw;
    raw(383, 0) = rec3.keys;
    raw(479, 384) = rec3.vptrs;
//one byte padding
    raw(511, 488) = rec3.state_vec3;
    return raw;
}

inline int set_record_to_table(ap_uint<256> *dram, const cuckoo_record_t rec, int t, uint64_t tbl_addr_ofs){
    ap_uint<512> half_bin_raw = 0;
    half_bin_raw(511, 256) = dram[tbl_addr_ofs];
    half_bin_raw(255, 0) = dram[tbl_addr_ofs + 1];
    cuckoo_rec512_t rec3_tgt = get_rec512_from_raw(half_bin_raw);
    update_record_to_rec512(rec3_tgt, rec, t);
    ap_uint<512> half_bin_raw_new = set_rec512_to_raw(rec3_tgt);
    dram[tbl_addr_ofs] = half_bin_raw_new(511, 256);
    dram[tbl_addr_ofs + 1] = half_bin_raw_new(255, 0);

    return 0;
}

int cuckoo_insert(ap_uint<256> *dram, const cuckoo_record_t new_rec, int depth){
    if(depth >= MAX_KICK_NUM){
        printf("cuckoo insert is not successful after %d kick\n", MAX_KICK_NUM);
        return -1;
    }

    cuckoo_hash_t hash = calc_addr_hash(new_rec.key);
    // std::cout << std::hex << "key: " << new_rec.key << std::endl;
    // std::cout << std::hex << "hash:" << (hash) << std::endl;

    // for(int i = 0; i < 6; i++){
    //     ap_uint<32> hash_value = get_bin_of_table(hash, i);
    //     ap_uint<32> tbl_addr = (i < 3? (ap_uint<32>)(hash_value * 4 * 0x20): (ap_uint<32>)((hash_value*4 +2) * 0x20));
    //     std::cout << "tbl_addr " << i << ": " << tbl_addr << std::endl;
    // }

    for(int i = 0; i < 6; i++){
        uint64_t tbl_addr_ofs;
        cuckoo_record_t rec_tgt = get_record_from_table(dram, hash, i, tbl_addr_ofs);
        
        // std::cout << i << "th is_valid: " << rec_tgt.valid << ", insert to " << tbl_addr_ofs * 0x20 << std::endl;
        if(rec_tgt.valid == 0){
            set_record_to_table(dram, new_rec, i, tbl_addr_ofs);
            return 0; 
        }
    }

    int ramdom_kick = (rand() % 6);
    uint64_t tbl_ofs_kick;
    cuckoo_record_t rec_kick = get_record_from_table(dram, hash, ramdom_kick, tbl_ofs_kick);
    int res = cuckoo_insert(dram, rec_kick, ++depth);
    if(res!=0)return -1;

    set_record_to_table(dram, new_rec, ramdom_kick, tbl_ofs_kick);
    return 0;
}

int buffer_print(char *key_ofname, ap_uint<256> *dram, char *value_ofname, value_pack *values, uint64_t nb_entry){
    auto start = std::chrono::high_resolution_clock::now();

    int out_fd = -1;
	ssize_t rc;

    std::cout << "start key.dat gen to " << key_ofname << std::endl;
    if (key_ofname) {
		out_fd = open(key_ofname, O_RDWR | O_CREAT | O_TRUNC | O_SYNC,
				0666);
		if (out_fd < 0) {
            fprintf(stderr, "unable to open output file %s, %d.\n", key_ofname, out_fd);
        }
	}

    rc = write(out_fd, dram, sizeof(ap_uint<256>) * TB_NUM*4);
    close(out_fd);

    std::cout << "start value.dat gen to " << value_ofname << std::endl;
    if (value_ofname) {
		out_fd = open(value_ofname, O_RDWR | O_CREAT | O_TRUNC | O_SYNC,
				0666);
		if (out_fd < 0) {
            fprintf(stderr, "unable to open output file %s, %d.\n", value_ofname, out_fd);
        }
	}
    rc = write(out_fd, values, HT128_VALUE_BYTE * nb_entry);
    close(out_fd);

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Elapsed time: " << elapsed.count() << " seconds" << std::endl;

    return 0;
}

void generate_shuffled_128bit_array(uint32_t n, std::vector<ap_uint<128>>& array) {
    array.clear();
    array.resize(n);

    std::random_device rd;
    std::mt19937_64 gen(rd());

    std::uniform_int_distribution<uint64_t> dist1(1ULL << 63, UINT64_MAX);
    std::uniform_int_distribution<uint64_t> dist2(0, UINT64_MAX);

    for (uint32_t i = 0; i < n; ++i) {
        array[i] = ((ap_uint<128>)dist1(gen) << 64) + (ap_uint<128>)dist2(gen);
    }

    std::shuffle(array.begin(), array.end(), gen);
}

void save_array_to_csv(const std::vector<ap_uint<128>>& array) {
    std::ofstream ofs(CSV_PATH);
    if (!ofs.is_open()) {
        std::cerr << "Error opening file " << CSV_PATH << std::endl;
        return;
    }

    // ofs << "Value" << std::endl;
    for (const auto& value : array) {
        // Hex
        ofs << value.to_string(16) << std::endl;
    }
    ofs.close();
}

int main(int argc, char* argv[]){
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << "<nb_entry> <key_ofname> <value_ofname>" << std::endl;
        return 1; 
    }

    uint64_t nb_entry = std::strtoull(argv[1], nullptr, 10);
    char key_ofname[200];
    char value_ofname[200];
    strcpy(key_ofname, argv[2]);
    strcpy(value_ofname, argv[3]);

    buffer_init();


    std::vector<ap_uint<128>> keys;
    generate_shuffled_128bit_array(nb_entry, keys);

    // insert CSV
    save_array_to_csv(keys);
    std::cout << "Array saved to " << CSV_PATH << std::endl;


    for(int i = 0; i < nb_entry; i++){
        struct cuckoo_record_t key = {
            .key = keys[i],
            .vptr = i,
            .valid = 1
        };
        values[i] = i;
        int res = cuckoo_insert(dram, key, 0);

        if(res < 0){
            std::cerr << "Error: insert " << i << "th item fail"  << std::endl;
            return -1;
        }       
    }

    buffer_print(key_ofname, dram, value_ofname, values, nb_entry);
}