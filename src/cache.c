#include "cache.h"
#include <string.h>

void hst_cache_init(hst_cache_entry_t *cache) {
    if (!cache) return;
    for (size_t i = 0; i < HST_CACHE_SIZE; ++i) {
        cache[i].sym_id = HST_SYMID_INVALID;
        cache[i].scope_id = HST_SCOPE_ID_INVALID;
        cache[i].handle = HST_HANDLE_INVALID;
    }
}

bool hst_cache_lookup(const hst_cache_entry_t *cache, uint32_t sym_id, uint32_t *out_scope_id, uint32_t *out_handle) {
    if (!cache || sym_id == HST_SYMID_INVALID) return false;

    uint32_t idx = sym_id & HST_CACHE_MASK;
    const hst_cache_entry_t *line = &cache[idx];

    if (line->sym_id == sym_id) {
        if (out_scope_id) *out_scope_id = line->scope_id;
        if (out_handle) *out_handle = line->handle;
        return true;
    }
    return false;
}

void hst_cache_insert(hst_cache_entry_t *cache, uint32_t sym_id, uint32_t scope_id, uint32_t handle) {
    if (!cache || sym_id == HST_SYMID_INVALID) return;

    uint32_t idx = sym_id & HST_CACHE_MASK;
    hst_cache_entry_t *line = &cache[idx];

    line->sym_id = sym_id;
    line->scope_id = scope_id;
    line->handle = handle;
}

uint32_t hst_cache_invalidate_scope(hst_cache_entry_t *cache, uint32_t scope_id) {
    if (!cache) return 0;

    uint32_t invalidated = 0;
    /* Fixed 64-iteration sweep: O(C) where C = 64 */
    for (size_t i = 0; i < HST_CACHE_SIZE; ++i) {
        if (cache[i].scope_id == scope_id) {
            cache[i].sym_id = HST_SYMID_INVALID;
            cache[i].scope_id = HST_SCOPE_ID_INVALID;
            cache[i].handle = HST_HANDLE_INVALID;
            invalidated++;
        }
    }
    return invalidated;
}

void hst_cache_clear(hst_cache_entry_t *cache) {
    hst_cache_init(cache);
}
