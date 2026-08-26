#ifndef HST_HASH_H
#define HST_HASH_H

#include "hst_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Deterministic integer mixing function for (sym_id, scope_id) as specified in SDD §11.5.
 * Uses multiplicative (Fibonacci) constants and XOR-shift.
 */
static inline uint32_t hst_hash_mix(uint32_t sym_id, uint32_t scope_id) {
    uint32_t h = (sym_id * 0x9E3779B1u) ^ (scope_id * 0x85EBCA6Bu);
    h ^= (h >> 15);
    return h;
}

/**
 * FNV-1a 32-bit string hash for string interner lookups.
 */
static inline uint32_t hst_hash_string(const char *str, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint8_t)str[i];
        h *= 16777619u;
    }
    return h;
}

#ifdef __cplusplus
}
#endif

#endif /* HST_HASH_H */
