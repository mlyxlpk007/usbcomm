#ifndef __HASH_H__
#define __HASH_H__

#include <stdint.h>

uint32_t murmur_hash3_32(const char  *data, uint32_t len, uint32_t seed); 
uint64_t murmur_hash3_64(uint8_t *data, uint32_t len, uint64_t seed);

#endif
