#pragma once

#include "de_encrypt.hpp"

// hash table info 
#define TABLE_SIZE 101  // size of hash table
#define KEY_SIZE 16

// struct of hash table 
typedef struct HashEntry {
    unsigned char key[KEY_SIZE];  
    unsigned char private_key[PRIVATE_KEY_LEN]; 
    unsigned char server_public_key[PUBLIC_KEY_LEN]; 
    unsigned char shared_key[SHARE_KEY_LEN];  
} HashEntry;

typedef struct HashTable {
    HashEntry *table1;  
    HashEntry *table2;  
} HashTable;

enum EntryType {
    PRIVATE_KEY,
    SERVER_PUBKEY,
    SHARED_KEY,
    NB_ENTRY_TYPE
};

void initHashTable(HashTable* ht);
int hs_key_insert(HashTable* ht, unsigned char* key);
int hs_value_insert(HashTable* ht, unsigned char* key, unsigned char* value, enum EntryType type);
unsigned char* hs_key_lookup(HashTable* ht, unsigned char* key, enum EntryType type);
