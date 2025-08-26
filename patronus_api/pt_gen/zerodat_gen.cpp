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


int main(int argc, char* argv[]){

    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <dat_byte> " << std::endl;
        return 1; 
    }
    uint64_t value = std::stoull(argv[1]);
    std::string dat_name= "zero" + std::to_string(value) + ".dat";
    char ofname[200];
    strcpy(ofname, dat_name.c_str());

    std::cout << "start gen" << dat_name << "(" << value << " byte)" << std::endl;
    
    //gen zero data
    uint8_t *zeros = (uint8_t *) calloc(value, sizeof(uint8_t));
    if (zeros == NULL) {
        std::cout << "fail to alloc memory for zero data" << std::endl;
    }

    //gen .dat
    int out_fd = -1;
	ssize_t rc;

    if (ofname) {
		out_fd = open(ofname, O_RDWR | O_CREAT | O_TRUNC | O_SYNC,
				0666);
		if (out_fd < 0) {
            fprintf(stderr, "unable to open output file %s, %d.\n", ofname, out_fd);
        }
	}
    rc = write(out_fd, zeros, value);
    close(out_fd);
    free(zeros);
    std::cout << "finish gen" << std::endl;


    return 0;
}