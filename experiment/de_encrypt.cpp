#include <iostream>

#include "secp256k1.h"
#include "secp256k1_ecdh.h"

#include "de_encrypt.hpp"
#include "pkt_gen.hpp"
#include "../deps/aes/aes.h"

// private key
void private_key_gen(uint64_t seed, uint8_t *private_key) {
    uint64_t out1 = seed ^ 0xA5A5A5A5A5A5A5A5;
    uint64_t out2 = seed ^ 0xB6B6B6B6B6B6B6B6;
    uint64_t out3 = seed ^ 0xC7C7C7C7C7C7C7C7;
    uint64_t out4 = seed ^ 0xD8D8D8D8D8D8D8D8;

    memcpy(private_key, &out1, 8);
    memcpy(private_key + 8, &out2, 8);
    memcpy(private_key + 16, &out3, 8);
    memcpy(private_key + 24, &out4, 8);

    for (int i = 0; i < 32 / 2; ++i) {
        uint8_t temp = private_key[i];
        private_key[i] = private_key[31 - i];
        private_key[31 - i] = temp;
    }
}

// public key
//Q: easy to memory leak 
int public_key_gen(uint8_t *private_key, uint8_t *public_key) {
    secp256k1_context *ctx = secp256k1_context_create(SECP256K1_CONTEXT_SIGN | SECP256K1_CONTEXT_VERIFY);
    if (!ctx) {
        printf("Failed to create secp256k1 context\n");
        return -1;
    }

    secp256k1_pubkey pubkey;
    int ret = secp256k1_ec_pubkey_create(ctx, &pubkey, private_key);
    if (ret != 1) {
        printf("Error generating public key\n");
        secp256k1_context_destroy(ctx);
        return -1;
    }

    size_t pubkey_len = PUBLIC_KEY_LEN+1;  
    uint8_t raw_public_key[PUBLIC_KEY_LEN+1];  
    ret = secp256k1_ec_pubkey_serialize(ctx, raw_public_key, &pubkey_len, &pubkey, SECP256K1_EC_UNCOMPRESSED);
    if (ret != 1) {
        printf("Error serializing public key\n");
        secp256k1_context_destroy(ctx);
        return -1;
    }

    memcpy(public_key, raw_public_key + 1, PUBLIC_KEY_LEN); 
    secp256k1_context_destroy(ctx);
    return 0;
}

// shared secret 
int shared_secret_gen( uint8_t *private_key, uint8_t *server_public_key, uint8_t *shared_secret) {
    
    uint8_t temp_shared_secret[64] = {0};
    secp256k1_context *ctx = secp256k1_context_create(SECP256K1_CONTEXT_SIGN | SECP256K1_CONTEXT_VERIFY);
    if (!ctx) {
        printf("Failed to create secp256k1 context\n");
        return -1;
    }

    if (!secp256k1_ec_seckey_verify(ctx, private_key)) {
        printf("Generated secret key is invalid. This indicates an issue with the random number generator.\n");
        // return 1;
    }

    uint8_t server_public_key1[65];
    server_public_key1[0] = 0x04;  
    memcpy(server_public_key1 + 1, server_public_key, 64); 
    
    secp256k1_pubkey pubkey;
    int ret = secp256k1_ec_pubkey_parse(ctx, &pubkey, server_public_key1, 65);  

    if (ret != 1) {
        printf("Error parsing client public key\n");
        secp256k1_context_destroy(ctx);
        return -1;
    }

    ret = secp256k1_ecdh1(ctx, temp_shared_secret, &pubkey, private_key,NULL,NULL);

    printf("temp shared secret (64 bytes): ");
    for (int i = 0; i < 64; i++) {
        printf("%02x", temp_shared_secret[i]);
    }
    printf("\n");

    // 888198ADE77FE6D68C53CDBE6F8584ADDE74302C4FE7B05731892DADDE754A5F32232C68AC3079611987977D6242E9717DC7099F5CB67DA0011B91C57F8C479A
    // 888198ADE77FE6D68C53CDBE6F8584ADDE74302C4FE7B05731892DADDE754A5F
    // 32232C68AC3079611987977D6242E9717DC7099F5CB67DA0011B91C57F8C479A

    if (ret != 0) {
        printf("Error computing shared secret\n");
        secp256k1_context_destroy(ctx);
        return -1;
    } 

    // temp to shared secret

    for (int t = 0; t < 32; t++) {
        shared_secret[t] = temp_shared_secret[63 - t]; 
    }


    // printf("share secret (64 bytes): ");
    //             for (int i = 0; i < 64; i++) {
    //                 printf("%02x", temp_shared_secret[i]);
    //             }
    //             printf("\n");

    secp256k1_context_destroy(ctx);
    return 0;
}

void encrypt_pkt(uint8_t *plaintext, uint16_t plaintext_len, uint8_t *ciphertext, uint8_t *shared_secret) { 
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, shared_secret); 

    size_t ofs = 0;
    size_t block_size = 16;  
    while (ofs < plaintext_len - block_size) {
        uint8_t block[16] = {0};  
        memcpy(block, plaintext + ofs, block_size);
        AES_ECB_encrypt(&ctx, block);
        memcpy(ciphertext + ofs, block, block_size);
        ofs += block_size;
    }

    uint8_t last_block[16] = {0};  

    size_t last_block_len = plaintext_len - ofs;
    memcpy(last_block, plaintext + ofs, last_block_len);

    AES_ECB_encrypt(&ctx, last_block);

    memcpy(ciphertext + ofs, last_block, block_size);
    // ciphertext_len = ((plaintext_len + 15) / 16) * 16;  
}



            