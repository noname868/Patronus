#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include <pthread.h>

#include "hashtable.hpp"

//Q: what I add is mutex, whose efficiency is low
pthread_mutex_t hasht_mutex = PTHREAD_MUTEX_INITIALIZER;

void initHashTable(HashTable* ht) {
    ht->table1 = (HashEntry *)calloc(TABLE_SIZE, sizeof(HashEntry));
    ht->table2 = (HashEntry *)calloc(TABLE_SIZE, sizeof(HashEntry));
}

uint32_t MurmurHash3_32(const unsigned char* key, size_t len, uint32_t seed) {
    const uint32_t c1 = 0xcc9e2d51;
    const uint32_t c2 = 0x1b873593;
    uint32_t hash = seed;
    const uint32_t *blocks = (const uint32_t *)(key);
    size_t nblocks = len / 4;

    for(size_t i = 0; i < nblocks; i++) {
        uint32_t k = blocks[i];
        k *= c1;
        k = (k << 15) | (k >> (32 - 15)); // Rotate left
        k *= c2;

        hash ^= k;
        hash = (hash << 13) | (hash >> (32 - 13)); // Rotate left
        hash = hash * 5 + 0xe6546b64;
    }

    const unsigned char *tail = (const unsigned char *)(key + nblocks * 4);
    uint32_t k = 0;
    switch(len & 3) {
        case 3: k ^= tail[2] << 16;
        case 2: k ^= tail[1] << 8;
        case 1: k ^= tail[0]; k *= c1; k = (k << 15) | (k >> (32 - 15)); k *= c2; hash ^= k;
    }

    hash ^= len;
    hash = hash ^ (hash >> 16);
    hash *= 0x85ebca6b;
    hash = hash ^ (hash >> 13);
    hash *= 0xc2b2ae35;
    hash = hash ^ (hash >> 16);

    return hash;
}


uint32_t FNV1a_32(const unsigned char* key, size_t len) {
    const uint32_t FNV_offset_basis = 0x811c9dc5;
    const uint32_t FNV_prime = 0x01000193;
    uint32_t hash = FNV_offset_basis;

    for (size_t i = 0; i < len; i++) {
        hash ^= key[i];           // XOR with the current byte
        hash *= FNV_prime;        // Multiply by FNV prime
    }

    return hash;
}

int hs_key_insert(HashTable* ht, unsigned char* key) {
    //key should not be 0
    unsigned char key0[KEY_SIZE] = {0};
    unsigned int index1 = MurmurHash3_32(key, KEY_SIZE, 0) % TABLE_SIZE;
    unsigned int index2 = FNV1a_32(key, KEY_SIZE) % TABLE_SIZE;

    if (memcmp(ht->table1[index1].key, key0, KEY_SIZE) == 0){
        pthread_mutex_lock(&hasht_mutex);
        memcpy(ht->table1[index1].key, key, KEY_SIZE);
        pthread_mutex_unlock(&hasht_mutex);
        return 1;
    }

    if (memcmp(ht->table1[index2].key, key0, KEY_SIZE) == 0) {
        pthread_mutex_lock(&hasht_mutex);
        memcpy(ht->table2[index2].key, key, KEY_SIZE);
        pthread_mutex_unlock(&hasht_mutex);
        return 1;
    }

    return 0; 
}

int hs_value_insert(HashTable* ht, unsigned char* key, unsigned char* value, enum EntryType type) {
    unsigned int index1 = MurmurHash3_32(key, KEY_SIZE, 0) % TABLE_SIZE;
    unsigned int index2 = FNV1a_32(key, KEY_SIZE) % TABLE_SIZE;

    switch(type){
        case PRIVATE_KEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table1[index1].private_key, value, PRIVATE_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table2[index2].private_key, value, PRIVATE_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }
        break;
        case SERVER_PUBKEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table1[index1].server_public_key, value, PUBLIC_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table2[index2].server_public_key, value, PUBLIC_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }
        break;
        case SHARED_KEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table1[index1].shared_key, value, SHARE_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                pthread_mutex_lock(&hasht_mutex);
                memcpy(ht->table2[index2].shared_key, value, SHARE_KEY_LEN);  
                pthread_mutex_unlock(&hasht_mutex);
                return 1;
            }
        break;
    }


    return 0;  
}

unsigned char* hs_key_lookup(HashTable* ht, unsigned char* key, enum EntryType type) {
    unsigned int index1 = MurmurHash3_32(key, KEY_SIZE, 0) % TABLE_SIZE;
    unsigned int index2 = FNV1a_32(key, KEY_SIZE) % TABLE_SIZE;

    switch(type){
        case PRIVATE_KEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                return ht->table1[index1].private_key;  
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                return ht->table2[index2].private_key;  
            }
        break;
        case SERVER_PUBKEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                return ht->table1[index1].server_public_key;  
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                return ht->table2[index2].server_public_key;  
            }
        break;
        case SHARED_KEY:
            if (memcmp(ht->table1[index1].key, key, KEY_SIZE) == 0) {
                return ht->table1[index1].shared_key;  
            }

            if (memcmp(ht->table2[index2].key, key, KEY_SIZE) == 0) {
                return ht->table2[index2].shared_key;  
            }
        break;
    }
    return 0;  
}

