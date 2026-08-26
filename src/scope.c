#include "scope.h"
#include <string.h>

hst_scope_frame_t *hst_scope_create(hst_pool_t *pool, hst_scope_id_t scope_id, uint32_t depth, hst_pool_mark_t mark) {
    if (!pool) return NULL;

    hst_scope_frame_t *frame = (hst_scope_frame_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_scope_frame_t), 8);
    if (!frame) return NULL;

    frame->scope_id = scope_id;
    frame->nesting_depth = depth;
    frame->pool_mark = mark;
    frame->tier = HST_TIER_A;
    frame->count = 0;

    frame->vector = (hst_index_entry_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_index_entry_t) * HST_TIER_A_MAX, 8);
    if (!frame->vector) return NULL;

    frame->table = NULL;
    frame->capacity = 0;
    frame->mask = 0;
    frame->ordered_root = NULL;
    frame->ordered_materialized = false;

    return frame;
}

hst_status_t hst_scope_probe(const hst_scope_frame_t *frame,
                             uint32_t sym_id,
                             uint32_t *out_handle,
                             uint32_t *out_probes) {
    return hst_scope_probe_ns(frame, NULL, sym_id, 0, out_handle, out_probes);
}

hst_status_t hst_scope_probe_ns(const hst_scope_frame_t *frame,
                                const hst_symbol_record_t *records,
                                uint32_t sym_id,
                                uint16_t namespace_mask,
                                uint32_t *out_handle,
                                uint32_t *out_probes) {
    if (!frame || sym_id == HST_SYMID_INVALID) return HST_INVALID_ARGUMENT;

    uint32_t probes = 0;

    if (frame->tier == HST_TIER_A) {
        for (uint32_t i = 0; i < frame->count; ++i) {
            probes++;
            if (frame->vector[i].sym_id == sym_id) {
                uint32_t handle = frame->vector[i].handle;
                if (!records || namespace_mask == 0 || (records[handle].flags & namespace_mask) != 0) {
                    if (out_probes) *out_probes = probes;
                    if (out_handle) *out_handle = handle;
                    return HST_OK;
                }
            }
        }
        if (out_probes) *out_probes = probes;
        return HST_NOT_FOUND;
    } else {
        uint32_t h = hst_hash_mix(sym_id, frame->scope_id);
        uint32_t mask = frame->mask;
        uint32_t idx = h & mask;

        while (frame->table[idx].sym_id != HST_SYMID_INVALID) {
            probes++;
            if (frame->table[idx].sym_id == sym_id) {
                uint32_t handle = frame->table[idx].handle;
                if (!records || namespace_mask == 0 || (records[handle].flags & namespace_mask) != 0) {
                    if (out_probes) *out_probes = probes;
                    if (out_handle) *out_handle = handle;
                    return HST_OK;
                }
            }
            idx = (idx + 1) & mask;
        }
        probes++;
        if (out_probes) *out_probes = probes;
        return HST_NOT_FOUND;
    }
}

hst_status_t hst_scope_promote_to_tier_b(hst_scope_frame_t *frame, hst_pool_t *pool) {
    if (!frame || !pool) return HST_INVALID_ARGUMENT;
    if (frame->tier == HST_TIER_B) return HST_OK;

    uint32_t capacity = HST_TIER_B_INIT_CAP;
    hst_index_entry_t *table = (hst_index_entry_t *)hst_pool_alloc_zeroed(
        pool, sizeof(hst_index_entry_t) * capacity, 8);
    if (!table) return HST_OUT_OF_MEMORY;

    uint32_t mask = capacity - 1;

    for (uint32_t i = 0; i < frame->count; ++i) {
        uint32_t sym_id = frame->vector[i].sym_id;
        uint32_t handle = frame->vector[i].handle;
        uint32_t h = hst_hash_mix(sym_id, frame->scope_id);
        uint32_t idx = h & mask;

        while (table[idx].sym_id != HST_SYMID_INVALID) {
            idx = (idx + 1) & mask;
        }
        table[idx].sym_id = sym_id;
        table[idx].handle = handle;
    }

    frame->table = table;
    frame->capacity = capacity;
    frame->mask = mask;
    frame->tier = HST_TIER_B;
    frame->ordered_materialized = false;

    return HST_OK;
}

static hst_status_t hst_scope_rehash_tier_b(hst_scope_frame_t *frame, hst_pool_t *pool) {
    uint32_t new_cap = frame->capacity * 2;
    if (new_cap < frame->capacity) return HST_OUT_OF_MEMORY;

    hst_index_entry_t *new_table = (hst_index_entry_t *)hst_pool_alloc_zeroed(
        pool, sizeof(hst_index_entry_t) * new_cap, 8);
    if (!new_table) return HST_OUT_OF_MEMORY;

    uint32_t new_mask = new_cap - 1;

    for (uint32_t i = 0; i < frame->capacity; ++i) {
        if (frame->table[i].sym_id != HST_SYMID_INVALID) {
            uint32_t sym_id = frame->table[i].sym_id;
            uint32_t handle = frame->table[i].handle;
            uint32_t h = hst_hash_mix(sym_id, frame->scope_id);
            uint32_t idx = h & new_mask;

            while (new_table[idx].sym_id != HST_SYMID_INVALID) {
                idx = (idx + 1) & new_mask;
            }
            new_table[idx].sym_id = sym_id;
            new_table[idx].handle = handle;
        }
    }

    frame->table = new_table;
    frame->capacity = new_cap;
    frame->mask = new_mask;
    frame->ordered_materialized = false;

    return HST_OK;
}

hst_status_t hst_scope_insert_entry(hst_scope_frame_t *frame,
                                    hst_pool_t *pool,
                                    uint32_t sym_id,
                                    uint32_t handle,
                                    bool *out_promoted,
                                    bool *out_rehashed) {
    if (!frame || !pool || sym_id == HST_SYMID_INVALID) return HST_INVALID_ARGUMENT;

    if (out_promoted) *out_promoted = false;
    if (out_rehashed) *out_rehashed = false;

    if (frame->tier == HST_TIER_A) {
        if (frame->count == HST_TIER_A_MAX) {
            hst_status_t st = hst_scope_promote_to_tier_b(frame, pool);
            if (st != HST_OK) return st;
            if (out_promoted) *out_promoted = true;
        } else {
            frame->vector[frame->count].sym_id = sym_id;
            frame->vector[frame->count].handle = handle;
            frame->count++;
            frame->ordered_materialized = false;
            return HST_OK;
        }
    }

    /* Tier-B Insert */
    if ((frame->count + 1) * HST_TIER_B_MAX_LOAD_DEN >= frame->capacity * HST_TIER_B_MAX_LOAD_NUM) {
        hst_status_t st = hst_scope_rehash_tier_b(frame, pool);
        if (st != HST_OK) return st;
        if (out_rehashed) *out_rehashed = true;
    }

    uint32_t h = hst_hash_mix(sym_id, frame->scope_id);
    uint32_t idx = h & frame->mask;

    while (frame->table[idx].sym_id != HST_SYMID_INVALID) {
        idx = (idx + 1) & frame->mask;
    }

    frame->table[idx].sym_id = sym_id;
    frame->table[idx].handle = handle;
    frame->count++;
    frame->ordered_materialized = false;

    return HST_OK;
}
