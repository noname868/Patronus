#pragma once

#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define PUBLIC_KEY_LEN 64
#define PRIVATE_KEY_LEN 32
#define SHARE_KEY_LEN 32

void private_key_gen(uint64_t seed, uint8_t *private_key);
int public_key_gen(uint8_t *private_key, uint8_t *public_key);
int shared_secret_gen( uint8_t *private_key, uint8_t *server_public_key, uint8_t *temp_shared_secret);
void encrypt_pkt(uint8_t *plaintext, uint16_t plaintext_len, uint8_t *ciphertext, uint8_t *shared_secret);