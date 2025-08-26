#include <fcntl.h>       // for open(), O_RDWR, O_CREAT, O_TRUNC, O_SYNC
#include <unistd.h>      // for write(), close()
#include <stdio.h>       // for fprintf(), stderr
#include <stdint.h>      // for uint64_t
#include <sys/types.h>   // for ssize_t
#include <fstream>
#include <cstdlib>
#include <chrono>
#include <bitset>

#include "hls_utils.hpp"
#include <xxhash.h>
#include "para.hpp"

/* transfer input csv to dat in hash function*/
/* the input csv is not allowed to have duplicate keys */

#define TB_NUM (1 << 23)

typedef ap_uint<256> key_pack;
typedef ap_uint<HT60_VALUE_BYTE * 8> value_pack;
#define KEY_BYTE 32

// /* Input of macro to choose data should in the range of 0-8 */
// #define GET_VALID(input, hash, key_set) (ap_uint<1>)\
//     ((input) == 0 ? (key_set[((hash >> 0 ) & 0x7FFFFF)].get_bit(252)) : \
//      (input) == 1 ? (key_set[((hash >> 0 ) & 0x7FFFFF)].get_bit(253)) : \
//      (input) == 2 ? (key_set[((hash >> 0 ) & 0x7FFFFF)].get_bit(254)) : \
//      (input) == 3 ? (key_set[((hash >> 20) & 0x7FFFFF)].get_bit(252)) : \
//      (input) == 4 ? (key_set[((hash >> 20) & 0x7FFFFF)].get_bit(253)) : \
//      (input) == 5 ? (key_set[((hash >> 20) & 0x7FFFFF)].get_bit(254)) : \
//      (input) == 6 ? (key_set[((hash >> 41) & 0x7FFFFF)].get_bit(252)) : \
//      (input) == 7 ? (key_set[((hash >> 41) & 0x7FFFFF)].get_bit(253)) : \
//      (input) == 8 ? (key_set[((hash >> 41) & 0x7FFFFF)].get_bit(254)) : \
//      0)
// #define GET_KEY(input, hash, key_set) (ap_uint<60>)\
//     ((input) == 0 ? key_set[((hash >> 0 ) & 0x7FFFFF)](59 ,0  ) : \
//      (input) == 1 ? key_set[((hash >> 0 ) & 0x7FFFFF)](119,60 ) : \
//      (input) == 2 ? key_set[((hash >> 0 ) & 0x7FFFFF)](179,120) : \
//      (input) == 3 ? key_set[((hash >> 20) & 0x7FFFFF)](59 ,0  ) : \
//      (input) == 4 ? key_set[((hash >> 20) & 0x7FFFFF)](119,60 ) : \
//      (input) == 5 ? key_set[((hash >> 20) & 0x7FFFFF)](179,120) : \
//      (input) == 6 ? key_set[((hash >> 41) & 0x7FFFFF)](59 ,0  ) : \
//      (input) == 7 ? key_set[((hash >> 41) & 0x7FFFFF)](119,60 ) : \
//      (input) == 8 ? key_set[((hash >> 41) & 0x7FFFFF)](179,120) : \
//      0)
// #define GET_VPTR(input, hash, key_set) (ap_uint<VALUE_BYTE>)\
//     ((input) == 0 ? key_set[((hash >> 0 ) & 0x7FFFFF)](203,180) : \
//      (input) == 1 ? key_set[((hash >> 0 ) & 0x7FFFFF)](227,204) : \
//      (input) == 2 ? key_set[((hash >> 0 ) & 0x7FFFFF)](251,228) : \
//      (input) == 3 ? key_set[((hash >> 20) & 0x7FFFFF)](203,180) : \
//      (input) == 4 ? key_set[((hash >> 20) & 0x7FFFFF)](227,204) : \
//      (input) == 5 ? key_set[((hash >> 20) & 0x7FFFFF)](251,228) : \
//      (input) == 6 ? key_set[((hash >> 41) & 0x7FFFFF)](203,180) : \
//      (input) == 7 ? key_set[((hash >> 41) & 0x7FFFFF)](227,204) : \
//      (input) == 8 ? key_set[((hash >> 41) & 0x7FFFFF)](251,228) : \
//      0)
// #define SET_VALID(input, hash, key_set, value) \
//     do { \
//         if ((input) == 0) key_set[((hash >> 0) & 0x7FFFFF)].set_bit(252, value); \
//         else if ((input) == 1) key_set[((hash >> 0) & 0x7FFFFF)].set_bit(253, value); \
//         else if ((input) == 2) key_set[((hash >> 0) & 0x7FFFFF)].set_bit(254, value); \
//         else if ((input) == 3) key_set[((hash >> 20) & 0x7FFFFF)].set_bit(252, value); \
//         else if ((input) == 4) key_set[((hash >> 20) & 0x7FFFFF)].set_bit(253, value); \
//         else if ((input) == 5) key_set[((hash >> 20) & 0x7FFFFF)].set_bit(254, value); \
//         else if ((input) == 6) key_set[((hash >> 41) & 0x7FFFFF)].set_bit(252, value); \
//         else if ((input) == 7) key_set[((hash >> 41) & 0x7FFFFF)].set_bit(253, value); \
//         else if ((input) == 8) key_set[((hash >> 41) & 0x7FFFFF)].set_bit(254, value); \
//     } while (0)
// #define SET_KEY(input, hash, key_set, value) \
//     do { \
//         if (input == 0) (key_set[((hash >> 0 ) & 0x7FFFFF)](59 ,0  ) = (ap_uint<60>)value); \
//         else if (input == 1) (key_set[((hash >> 0 ) & 0x7FFFFF)](119,60 ) = (ap_uint<60>)value); \
//         else if (input == 2) (key_set[((hash >> 0 ) & 0x7FFFFF)](179,120) = (ap_uint<60>)value); \
//         else if (input == 3) (key_set[((hash >> 20) & 0x7FFFFF)](59 ,0  ) = (ap_uint<60>)value); \
//         else if (input == 4) (key_set[((hash >> 20) & 0x7FFFFF)](119,60 ) = (ap_uint<60>)value); \
//         else if (input == 5) (key_set[((hash >> 20) & 0x7FFFFF)](179,120) = (ap_uint<60>)value); \
//         else if (input == 6) (key_set[((hash >> 41) & 0x7FFFFF)](59 ,0  ) = (ap_uint<60>)value); \
//         else if (input == 7) (key_set[((hash >> 41) & 0x7FFFFF)](119,60 ) = (ap_uint<60>)value); \
//         else if (input == 8) (key_set[((hash >> 41) & 0x7FFFFF)](179,120) = (ap_uint<60>)value); \
//     } while(0)
// #define SET_VPTR(input, hash, key_set, value) \
//     do { \
//         if (input == 0)  (key_set[((hash >> 0 ) & 0x7FFFFF)](203,180) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 1) (key_set[((hash >> 0 ) & 0x7FFFFF)](227,204) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 2) (key_set[((hash >> 0 ) & 0x7FFFFF)](251,228) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 3) (key_set[((hash >> 20) & 0x7FFFFF)](203,180) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 4) (key_set[((hash >> 20) & 0x7FFFFF)](227,204) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 5) (key_set[((hash >> 20) & 0x7FFFFF)](251,228) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 6) (key_set[((hash >> 41) & 0x7FFFFF)](203,180) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 7) (key_set[((hash >> 41) & 0x7FFFFF)](227,204) = (ap_uint<VALUE_BYTE>)value); \
//         else if (input == 8) (key_set[((hash >> 41) & 0x7FFFFF)](251,228) = (ap_uint<VALUE_BYTE>)value); \
//     } while(0)



#define GET_VALID(input, hash, key_set) (ap_uint<1>)\
    ((input) == 0 ? (key_set[((hash >> 0 ) & 0x7FFFFF)].get_bit(252)) : \
     (input) == 1 ? (key_set[((hash >> 20) & 0x7FFFFF)].get_bit(253)) : \
     (input) == 2 ? (key_set[((hash >> 41) & 0x7FFFFF)].get_bit(254)) : \
     0)

#define GET_KEY(input, hash, key_set) (ap_uint<60>)\
    ((input) == 0 ? key_set[((hash >> 0 ) & 0x7FFFFF)](59, 0) : \
     (input) == 1 ? key_set[((hash >> 20 ) & 0x7FFFFF)](119, 60) : \
     (input) == 2 ? key_set[((hash >> 41 ) & 0x7FFFFF)](179, 120) : \
     0)

#define GET_VPTR(input, hash, key_set) (ap_uint<HT60_VALUE_BYTE>)\
    ((input) == 0 ? key_set[((hash >> 0 ) & 0x7FFFFF)](203,180) : \
     (input) == 1 ? key_set[((hash >> 20 ) & 0x7FFFFF)](227,204) : \
     (input) == 2 ? key_set[((hash >> 41 ) & 0x7FFFFF)](251,228) : \
     0)

#define SET_VALID(input, hash, key_set, value) \
    do { \
        if ((input) == 0) key_set[((hash >> 0) & 0x7FFFFF)].set_bit(252, value); \
        else if ((input) == 1) key_set[((hash >> 20) & 0x7FFFFF)].set_bit(253, value); \
        else if ((input) == 2) key_set[((hash >> 41) & 0x7FFFFF)].set_bit(254, value); \
    } while (0)

#define SET_KEY(input, hash, key_set, value) \
    do { \
        if ((input) == 0) (key_set[((hash >> 0) & 0x7FFFFF)](59,0) = (ap_uint<60>)value); \
        else if ((input) == 1) (key_set[((hash >> 20) & 0x7FFFFF)](119,60) = (ap_uint<60>)value); \
        else if ((input) == 2) (key_set[((hash >> 41) & 0x7FFFFF)](179,120) = (ap_uint<60>)value); \
    } while(0)

#define SET_VPTR(input, hash, key_set, value) \
    do { \
        if ((input) == 0) (key_set[((hash >> 0) & 0x7FFFFF)](203,180) = (ap_uint<HT60_VALUE_BYTE>)value); \
        else if ((input) == 1) (key_set[((hash >> 20) & 0x7FFFFF)](227,204) = (ap_uint<HT60_VALUE_BYTE>)value); \
        else if ((input) == 2) (key_set[((hash >> 41) & 0x7FFFFF)](251,228) = (ap_uint<HT60_VALUE_BYTE>)value); \
    } while(0)

typedef ap_uint<64> xxhash_t;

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

// template <int DBW>
// inline xxhash_t xxhash_ap_uint (ap_uint<DBW> data, unsigned int seed = 0x34567890)
// {
//     constexpr int NU64 = (DBW+1)/64;
//     uint64_t dints[NU64];
//     for (int i = 0; i < NU64; i++) {
//         #pragma HLS unroll
//         dints[i] = data(i*64+63, i*64);
//     }
//     auto hv = xxhash_bufptr<NU64*8> ((char *)dints, seed);
//     return hv;
// }

void key_vptr_set(ap_uint<60> key, uint64_t vbid, key_pack *keys, xxhash_t hash, int t){
    SET_VALID(t, hash, keys, 1);
    SET_KEY(t, hash, keys, key);
    SET_VPTR(t, hash, keys, vbid);
}

int cuckoo_insert(ap_uint<60> key, key_pack *keys, uint64_t vbid, int depth){
    ap_uint<60> key_now = key;
    uint64_t vbid_now = vbid;
    srand(0x123);

    // std::cout << "depth:" << depth << std::endl;
    if(depth >= MAX_KICK_NUM){
        printf("cuckoo insert is not successful after %d kick\n", MAX_KICK_NUM);
        return -1;
    }

    xxhash_t hash = xxhash_ap_uint<60>(key_now);

    for(int i = 0; i < 3; i++){
        ap_uint<1> is_valid = GET_VALID(i, hash, keys);
        // std::cout << "is_valid: " << is_valid << std::endl;

        if(is_valid == 0){
            key_vptr_set(key_now, vbid_now, keys, hash, i);
            // std::cout << std::hex << "is_valid: " << GET_VALID(i, hash, keys) <<
            //              " ,key_choose: "<< keys[((hash >> 0 ) & 0x7FFFFF)](59 ,0  ) <<
            //              " ,vptr: " << GET_VPTR(i, hash, keys)<<std::endl;
            // std::cout << std::hex << "hash: " << hash << ",i: " << i << std::endl;
            // std::cout << std::hex << "hash1: " << ((hash >> 0  ) & 0x7FFFFF) << std::endl;
            // std::cout << std::hex << "hash2: " << ((hash >> 20 ) & 0x7FFFFF) << std::endl;
            // std::cout << std::hex << "hash3: " << ((hash >> 41 ) & 0x7FFFFF) << std::endl;
            return 0;
        }
    }

    int ramdom_kick = (rand() % 3);
    ap_uint<60>  key_kick = (ap_uint<60>) GET_KEY(ramdom_kick, hash, keys);
    uint64_t vbid_kick = GET_VPTR(ramdom_kick, hash, keys);
    int res = cuckoo_insert(key_kick, keys, vbid_kick, ++depth);
    if(res!=0)return -1;
    
    key_vptr_set(key_now, vbid_now, keys, hash, ramdom_kick);
    return 0;
}

//NB should be divisible by 8 
//convert hex string to NB byte data
template <int NB>
ap_uint<NB*8> from_hex_string(const std::string &hex_string) {
    ap_uint<NB*8> data;
    for (size_t i = 0; i < NB; i = i + 8) {
        std::string chunk = hex_string.substr(i * 2, 16); // Get 16 hex characters for each 64 bits
        // std::cout << std::hex << "chunk:" << chunk << std::endl;
        data(AP_BSL(NB - 1 - i, NB - 8 - i)) = std::stoul(chunk, nullptr, 16); // Convert to uint64_t using base 16
    }

    return data;
}


int main(int argc, char* argv[]){
    // // read data
    // std::string in_csv;
    // std::cout << "csv to be processed is : ";
    // std::cin >> in_csv;
    // std::cout << std::endl;;
    // std::ifstream file(in_csv); 
    // std::cout << "start traslate " << in_csv <<  "." << std::endl;

    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <in_csv_file> <key_ofname> <value_ofname>" << std::endl;
        return 1; 
    }
    std::string in_csv_file = argv[1];
    char key_ofname[200];
    char value_ofname[200];
    strcpy(key_ofname, argv[2]);
    strcpy(value_ofname, argv[3]);

    std::ifstream file(in_csv_file); 
    std::cout << "start traslate " << in_csv_file <<  "." << std::endl;

    std::string line, cell;

    //initialize ket set
    key_pack *keys;
    keys = (key_pack *)malloc(TB_NUM * sizeof(key_pack));
    if(keys == NULL){
        std::cerr << "Error: fail in malloc keys cache" << std::endl;
        return -1;
    }
    for (uint32_t i = 0; i < TB_NUM; ++i) {
        keys[i] = 0;
    }

    //initialize value set
    value_pack *values;
    values = (value_pack *)malloc(HT60_MAX_ENTRY_NUM * sizeof(value_pack));
    if(values == NULL){
        std::cerr << "Error: fail in malloc values cache" << std::endl;
        return -1;
    }
    for (uint32_t i = 0; i < HT60_MAX_ENTRY_NUM; ++i) {
        values[i] = 0;
    }

    // Check if the file opened successfully
    if (!file.is_open()) {
        std::cerr << "Error: Could not open the in-csv file." << std::endl;
        return 1;
    }

    // Read the file line by line
    ap_uint<24> vbid = 0;
    while (std::getline(file, line)) {
        std::stringstream lineStream(line);  // Convert the line into a stringstream

        // Get the first cell (column) from the line
        if (std::getline(lineStream, cell, ',')) {
            ap_uint<60> key = std::stoul(cell, nullptr, 16);
            // std::cout << std::hex << "key:" << key << std::endl;
            int res = cuckoo_insert(key, keys, vbid, 0);
            if(res < 0){
                std::cerr << "Error: insert " << vbid << "th item fail"  << std::endl;
                return -1;
            }
        }

        if (std::getline(lineStream, cell, ',')) {
            if(vbid >= HT60_MAX_ENTRY_NUM) {
                std::cerr << "Error: over max entry nb, please set a bigger MAX_ENTRY_NUM" << std::endl;
                return -1;
            } 
            value_pack value = from_hex_string<64>(cell);
            // std::cout << std::hex << "value:" << value << std::endl;
            values[vbid] = value;
        }
        vbid++;
    }

    file.close();  // Close the file

    std::cout << "finish data insert" << std::endl;

    auto start = std::chrono::high_resolution_clock::now();

    int out_fd = -1;
	ssize_t rc;

    std::cout << "start key.dat gen to" << key_ofname << std::endl;
    if (key_ofname) {
		out_fd = open(key_ofname, O_RDWR | O_CREAT | O_TRUNC | O_SYNC,
				0666);
		if (out_fd < 0) {
            fprintf(stderr, "unable to open output file %s, %d.\n", key_ofname, out_fd);
        }
	}
    rc = write(out_fd, keys, KEY_BYTE * TB_NUM);
    close(out_fd);

    std::cout << "start value.dat gen to" << value_ofname << std::endl;
    if (value_ofname) {
		out_fd = open(value_ofname, O_RDWR | O_CREAT | O_TRUNC | O_SYNC,
				0666);
		if (out_fd < 0) {
            fprintf(stderr, "unable to open output file %s, %d.\n", value_ofname, out_fd);
        }
	}
    rc = write(out_fd, values, HT60_VALUE_BYTE * vbid);
    close(out_fd);

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Elapsed time: " << elapsed.count() << " seconds" << std::endl;

    return 0;
}