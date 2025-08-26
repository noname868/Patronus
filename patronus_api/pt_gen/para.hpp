#pragma once
/* note: in csv file, key should be 60 bit, value should map to VALUE_BYTE */

//max kick time for cockoo hash
#define MAX_KICK_NUM 10

//max entry num can be installed
#define HT60_MAX_ENTRY_NUM (8 * 1024 *1024)
#define HT128_MAX_ENTRY_NUM (1 * 1024 *1024)

//byte of value (must be multiple of 64)
#define HT60_VALUE_BYTE 64
#define HT128_VALUE_BYTE 128
