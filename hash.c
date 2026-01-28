#include "hash.h"

uint32_t murmur_hash3_32(const char *data, uint32_t len, uint32_t seed) {
    const uint32_t c1 = 0x796b1051;
    const uint32_t c2 = 0xe6546b64;
    const uint32_t mask = 0xFFFFFFFF;

    uint32_t h = seed;
    uint32_t k;

    while (len >= 4) {
        uint32_t k = *(uint32_t *)data++;
        k *= c1;
        k ^= k >> 16;
        k *= c2;
        k ^= k >> 13;
        h *= c1;
        h ^= k;
        h ^= h >> 16;
        len -= 4;
    }

    switch (len) {
        case 3:
            h ^= *(uint8_t *)data++ << 16;
            h ^= *(uint8_t *)data++ << 8;
            h ^= *(uint8_t *)data++;
            h *= c1;
            h ^= h >> 16;
            h *= c2;
            h ^= h >> 13;
            break;
        case 2:
            h ^= *(uint8_t *)data++ << 16;
            h ^= *(uint8_t *)data++ << 8;
            h *= c1;
            h ^= h >> 16;
            h *= c2;
            h ^= h >> 13;
            break;
        case 1:
            h ^= *(uint8_t *)data++ << 16;
            h *= c1;
            h ^= h >> 16;
            h *= c2;
            h ^= h >> 13;
            break;
        default:
            break;
    }

    h ^= h >> 16;
    h *= c1;
    h ^= h >> 16;
    h *= c2;
    h ^= h >> 13;

    return h & mask;
}

uint64_t murmur_hash3_64(uint8_t *data, uint32_t len, uint64_t seed) {
    const uint64_t c1 = 0x85ebca6b;
    const uint64_t c2 = 0xc2b2ae35;
    const uint64_t mask = 0xFFFFFFFFFFFFFFFF;

    uint64_t h = seed;
    uint64_t k;

    while (len >= 8) {
        uint64_t k = *(uint64_t *)data++;
        k *= c1;
        k ^= k >> 32;
        k *= c2;
        k ^= k >> 32;
        h *= c1;
        h ^= k;
        h ^= h >> 32;
        len -= 8;
    }

    switch (len) {
        case 7:
            h ^= *(uint8_t *)data++ << 48;
            h ^= *(uint8_t *)data++ << 40;
            h ^= *(uint8_t *)data++ << 32;
            h ^= *(uint8_t *)data++ << 24;
            h ^= *(uint8_t *)data++ << 16;
            h ^= *(uint8_t *)data++ << 8;
            h ^= *(uint8_t *)data++;
            h *= c1;
            h ^= h >> 32;
            h *= c2;
            h ^= h >> 32;
            break;
        case 6:
            h ^= *(uint8_t *)data++ << 48;
            h ^= *(uint8_t *)data++ << 40;
            h ^= *(uint8_t *)data++ << 32;
            h ^= *(uint8_t *)data++ << 24;
            h ^= *(uint8_t *)data++ << 16;
            h ^= *(uint8_t *)data++;
            h *= c1;
            h ^= h >> 32;
            h *= c2;
            h ^= h >> 32;
            break;
        
        default:
            break;
    }

    h ^= h >> 32;
    h *= c1;
    h ^= h >> 32;
    h *= c2;
    h ^= h >> 32;

    return h & mask;
}

