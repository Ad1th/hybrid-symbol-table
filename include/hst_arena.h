#ifndef HST_ARENA_H
#define HST_ARENA_H

#include "hst_types.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hst_chunk {
    uint8_t *data;
    size_t capacity;
    size_t used;
} hst_chunk_t;

typedef struct hst_pool {
    size_t chunk_size;
    size_t chunk_count;
    size_t chunk_capacity;
    hst_chunk_t **chunks;
    size_t current_chunk_idx;
    size_t total_allocated;
    size_t peak_allocated;
} hst_pool_t;

/**
 * Creates a new memory pool with the given chunk size (default 64 KiB if 0).
 * Exactly one malloc per chunk is performed as new chunks are needed.
 */
hst_pool_t *hst_pool_create(size_t chunk_size);

/**
 * Allocates `size` bytes aligned to `alignment` (must be power of 2, default 8).
 */
void *hst_pool_alloc(hst_pool_t *pool, size_t size, size_t alignment);

/**
 * Allocates `size` bytes aligned to `alignment` and zeroes the memory.
 */
void *hst_pool_alloc_zeroed(hst_pool_t *pool, size_t size, size_t alignment);

/**
 * Captures the current top allocation mark of the pool.
 */
hst_pool_mark_t hst_pool_mark(const hst_pool_t *pool);

/**
 * Rewinds the pool to a previously saved mark in constant time.
 * All memory allocated after the mark becomes available for future allocations.
 */
void hst_pool_rewind(hst_pool_t *pool, hst_pool_mark_t mark);

/**
 * Destroys the pool and frees all underlying chunk allocations.
 */
void hst_pool_destroy(hst_pool_t *pool);

/**
 * Resets the pool without freeing chunk buffers (retaining chunk memory for reuse).
 */
void hst_pool_reset(hst_pool_t *pool);

/**
 * Returns current total live allocated bytes across all chunks.
 */
size_t hst_pool_total_allocated(const hst_pool_t *pool);

/**
 * Returns total number of chunks currently managed by the pool.
 */
size_t hst_pool_chunk_count(const hst_pool_t *pool);

/**
 * Returns peak bytes allocated over the pool lifetime.
 */
size_t hst_pool_peak_allocated(const hst_pool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* HST_ARENA_H */
