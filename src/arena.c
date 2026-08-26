#include "hst_arena.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#define HST_DEFAULT_CHUNK_CAPACITY (64u * 1024u)
#define HST_DEFAULT_ALIGNMENT 8u

static hst_chunk_t *hst_chunk_create(size_t capacity) {
    hst_chunk_t *chunk = (hst_chunk_t *)malloc(sizeof(hst_chunk_t) + capacity);
    if (!chunk) return NULL;
    chunk->data = (uint8_t *)(chunk + 1);
    chunk->capacity = capacity;
    chunk->used = 0;
    return chunk;
}

hst_pool_t *hst_pool_create(size_t chunk_size) {
    if (chunk_size == 0) {
        chunk_size = HST_DEFAULT_CHUNK_CAPACITY;
    }

    hst_pool_t *pool = (hst_pool_t *)malloc(sizeof(hst_pool_t));
    if (!pool) return NULL;

    pool->chunk_size = chunk_size;
    pool->chunk_capacity = 8;
    pool->chunk_count = 0;
    pool->chunks = (hst_chunk_t **)malloc(sizeof(hst_chunk_t *) * pool->chunk_capacity);
    if (!pool->chunks) {
        free(pool);
        return NULL;
    }

    hst_chunk_t *first_chunk = hst_chunk_create(chunk_size);
    if (!first_chunk) {
        free(pool->chunks);
        free(pool);
        return NULL;
    }

    pool->chunks[0] = first_chunk;
    pool->chunk_count = 1;
    pool->current_chunk_idx = 0;
    pool->total_allocated = 0;
    pool->peak_allocated = 0;

    return pool;
}

void *hst_pool_alloc(hst_pool_t *pool, size_t size, size_t alignment) {
    if (!pool || size == 0) return NULL;
    if (alignment == 0) alignment = HST_DEFAULT_ALIGNMENT;

    /* Align based on absolute address */
    hst_chunk_t *current = pool->chunks[pool->current_chunk_idx];
    uintptr_t current_addr = (uintptr_t)(current->data + current->used);
    uintptr_t aligned_addr = (current_addr + alignment - 1) & ~(uintptr_t)(alignment - 1);
    size_t offset = (size_t)(aligned_addr - (uintptr_t)current->data);

    if (offset + size <= current->capacity) {
        void *ptr = (void *)aligned_addr;
        current->used = offset + size;
        pool->total_allocated += size;
        if (pool->total_allocated > pool->peak_allocated) {
            pool->peak_allocated = pool->total_allocated;
        }
        return ptr;
    }

    /* Check if next chunk already exists from a previous mark/rewind */
    if (pool->current_chunk_idx + 1 < pool->chunk_count) {
        pool->current_chunk_idx++;
        current = pool->chunks[pool->current_chunk_idx];
        current->used = 0;
        current_addr = (uintptr_t)current->data;
        aligned_addr = (current_addr + alignment - 1) & ~(uintptr_t)(alignment - 1);
        offset = (size_t)(aligned_addr - (uintptr_t)current->data);
        if (offset + size <= current->capacity) {
            void *ptr = (void *)aligned_addr;
            current->used = offset + size;
            pool->total_allocated += size;
            if (pool->total_allocated > pool->peak_allocated) {
                pool->peak_allocated = pool->total_allocated;
            }
            return ptr;
        }
    }

    /* Allocate new chunk */
    size_t new_capacity = pool->chunk_size;
    if (size + alignment > new_capacity) {
        new_capacity = size + alignment + pool->chunk_size;
    }

    hst_chunk_t *new_chunk = hst_chunk_create(new_capacity);
    if (!new_chunk) return NULL;

    /* Grow chunk array if necessary */
    if (pool->chunk_count >= pool->chunk_capacity) {
        size_t new_cap = pool->chunk_capacity * 2;
        hst_chunk_t **new_chunks = (hst_chunk_t **)realloc(pool->chunks, sizeof(hst_chunk_t *) * new_cap);
        if (!new_chunks) {
            free(new_chunk);
            return NULL;
        }
        pool->chunks = new_chunks;
        pool->chunk_capacity = new_cap;
    }

    pool->chunks[pool->chunk_count] = new_chunk;
    pool->current_chunk_idx = pool->chunk_count;
    pool->chunk_count++;

    current = new_chunk;
    current_addr = (uintptr_t)current->data;
    aligned_addr = (current_addr + alignment - 1) & ~(uintptr_t)(alignment - 1);
    offset = (size_t)(aligned_addr - (uintptr_t)current->data);

    void *ptr = (void *)aligned_addr;
    current->used = offset + size;
    pool->total_allocated += size;
    if (pool->total_allocated > pool->peak_allocated) {
        pool->peak_allocated = pool->total_allocated;
    }
    return ptr;
}

void *hst_pool_alloc_zeroed(hst_pool_t *pool, size_t size, size_t alignment) {
    void *ptr = hst_pool_alloc(pool, size, alignment);
    if (ptr) {
        memset(ptr, 0, size);
    }
    return ptr;
}

hst_pool_mark_t hst_pool_mark(const hst_pool_t *pool) {
    hst_pool_mark_t mark = {0, 0, 0};
    if (!pool) return mark;

    mark.chunk_index = pool->current_chunk_idx;
    mark.chunk_offset = pool->chunks[pool->current_chunk_idx]->used;
    mark.total_allocated = pool->total_allocated;
    return mark;
}

void hst_pool_rewind(hst_pool_t *pool, hst_pool_mark_t mark) {
    if (!pool) return;
    if (mark.chunk_index >= pool->chunk_count) return;

    /* Reset used offsets for chunks after mark */
    for (size_t i = mark.chunk_index + 1; i < pool->chunk_count; ++i) {
        pool->chunks[i]->used = 0;
    }

    pool->current_chunk_idx = mark.chunk_index;
    pool->chunks[mark.chunk_index]->used = mark.chunk_offset;
    pool->total_allocated = mark.total_allocated;
}

void hst_pool_reset(hst_pool_t *pool) {
    if (!pool) return;
    for (size_t i = 0; i < pool->chunk_count; ++i) {
        pool->chunks[i]->used = 0;
    }
    pool->current_chunk_idx = 0;
    pool->total_allocated = 0;
}

void hst_pool_destroy(hst_pool_t *pool) {
    if (!pool) return;
    for (size_t i = 0; i < pool->chunk_count; ++i) {
        free(pool->chunks[i]);
    }
    free(pool->chunks);
    free(pool);
}

size_t hst_pool_total_allocated(const hst_pool_t *pool) {
    return pool ? pool->total_allocated : 0;
}

size_t hst_pool_chunk_count(const hst_pool_t *pool) {
    return pool ? pool->chunk_count : 0;
}

size_t hst_pool_peak_allocated(const hst_pool_t *pool) {
    return pool ? pool->peak_allocated : 0;
}
