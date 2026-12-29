/* The bytes the link and the files share: little-endian numbers, and the CRC-16 of the FIT format, which both use */
#pragma once

#include <stddef.h>
#include <stdint.h>

static inline void put_le(uint8_t *at, uint64_t v, int n) {
    for (int i = 0; i < n; i++) {
        at[i] = (uint8_t)(v >> (8 * i));
    }
}

static inline uint64_t get_le(const uint8_t *at, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) {
        v |= (uint64_t)at[i] << (8 * i);
    }
    return v;
}

/* 0 over bytes that end in their own CRC */
uint16_t xero_crc(const uint8_t *d, size_t n);
