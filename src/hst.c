#include "hst.h"
#include "cache.h"
#include "scope.h"
#include "ordered_index.h"
#include <stdlib.h>
#include <string.h>

struct hst_table {
    hst_pool_t *pool;             /* Scope-local bump arena (rewound on scope exit) */
    hst_pool_t *interner_pool;    /* Translation-unit permanent interner arena */
    hst_interner_t *interner;
    hst_cache_entry_t cache[HST_CACHE_SIZE];

    hst_scope_frame_t **scope_stack;
    size_t *scope_record_marks;   /* record_count at entry of each scope */
    size_t scope_stack_size;
    size_t scope_stack_capacity;
    uint32_t next_scope_id;

    hst_symbol_record_t *records;
    size_t record_count;
    size_t record_capacity;

    hst_metrics_t metrics;
};

static bool is_scope_live(const hst_table_t *table, uint32_t scope_id) {
    if (!table || scope_id == HST_SCOPE_ID_INVALID) return false;
    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        if (table->scope_stack[i]->scope_id == scope_id) {
            return true;
        }
    }
    return false;
}

hst_status_t hst_create(const hst_config_t *config, hst_table_t **out_table) {
    if (!out_table) return HST_INVALID_ARGUMENT;

    size_t chunk_size = config ? config->arena_chunk_size : HST_ARENA_CHUNK_SIZE;
    size_t interner_slots = config ? config->initial_interner_slots : 1024;
    size_t rec_cap = config ? config->initial_record_capacity : 1024;
    size_t scope_cap = config ? config->initial_scope_capacity : 64;

    if (chunk_size == 0) chunk_size = HST_ARENA_CHUNK_SIZE;
    if (interner_slots == 0) interner_slots = 1024;
    if (rec_cap == 0) rec_cap = 1024;
    if (scope_cap == 0) scope_cap = 64;

    hst_pool_t *pool = hst_pool_create(chunk_size);
    if (!pool) return HST_OUT_OF_MEMORY;

    hst_pool_t *interner_pool = hst_pool_create(chunk_size);
    if (!interner_pool) {
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    hst_table_t *table = (hst_table_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_table_t), 8);
    if (!table) {
        hst_pool_destroy(interner_pool);
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    table->pool = pool;
    table->interner_pool = interner_pool;
    table->interner = hst_interner_create(interner_pool, interner_slots);
    if (!table->interner) {
        hst_pool_destroy(interner_pool);
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    hst_cache_init(table->cache);

    table->scope_stack_capacity = scope_cap;
    table->scope_stack_size = 0;
    table->scope_stack = (hst_scope_frame_t **)hst_pool_alloc_zeroed(
        pool, sizeof(hst_scope_frame_t *) * scope_cap, 8);
    table->scope_record_marks = (size_t *)hst_pool_alloc_zeroed(
        pool, sizeof(size_t) * scope_cap, 8);
    if (!table->scope_stack || !table->scope_record_marks) {
        hst_pool_destroy(interner_pool);
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    table->record_capacity = rec_cap;
    table->record_count = 0;
    table->records = (hst_symbol_record_t *)hst_pool_alloc_zeroed(
        pool, sizeof(hst_symbol_record_t) * rec_cap, 8);
    if (!table->records) {
        hst_pool_destroy(interner_pool);
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    hst_metrics_reset(&table->metrics);
    table->next_scope_id = 0;

    /* Automatically create the global scope (scope_id = 0) */
    hst_pool_mark_t mark = hst_pool_mark(pool);
    hst_scope_frame_t *global_scope = hst_scope_create(pool, table->next_scope_id++, 0, mark);
    if (!global_scope) {
        hst_pool_destroy(interner_pool);
        hst_pool_destroy(pool);
        return HST_OUT_OF_MEMORY;
    }

    table->scope_record_marks[0] = 0;
    table->scope_stack[table->scope_stack_size++] = global_scope;
    table->metrics.scope_entries++;

    *out_table = table;
    return HST_OK;
}

void hst_destroy(hst_table_t *table) {
    if (!table) return;
    hst_pool_destroy(table->interner_pool);
    hst_pool_destroy(table->pool);
}

hst_status_t hst_enter_scope(hst_table_t *table, hst_scope_id_t *out_scope_id) {
    if (!table) return HST_INVALID_ARGUMENT;

    if (table->scope_stack_size >= table->scope_stack_capacity) {
        size_t new_cap = table->scope_stack_capacity * 2;
        hst_scope_frame_t **new_stack = (hst_scope_frame_t **)hst_pool_alloc_zeroed(
            table->pool, sizeof(hst_scope_frame_t *) * new_cap, 8);
        size_t *new_marks = (size_t *)hst_pool_alloc_zeroed(
            table->pool, sizeof(size_t) * new_cap, 8);
        if (!new_stack || !new_marks) return HST_OUT_OF_MEMORY;
        memcpy(new_stack, table->scope_stack, sizeof(hst_scope_frame_t *) * table->scope_stack_size);
        memcpy(new_marks, table->scope_record_marks, sizeof(size_t) * table->scope_stack_size);
        table->scope_stack = new_stack;
        table->scope_record_marks = new_marks;
        table->scope_stack_capacity = new_cap;
    }

    uint32_t new_depth = (uint32_t)table->scope_stack_size;
    hst_pool_mark_t mark = hst_pool_mark(table->pool);
    uint32_t sid = table->next_scope_id++;

    hst_scope_frame_t *frame = hst_scope_create(table->pool, sid, new_depth, mark);
    if (!frame) return HST_OUT_OF_MEMORY;

    table->scope_record_marks[table->scope_stack_size] = table->record_count;
    table->scope_stack[table->scope_stack_size++] = frame;
    table->metrics.scope_entries++;

    if (out_scope_id) *out_scope_id = sid;
    return HST_OK;
}

hst_status_t hst_exit_scope(hst_table_t *table) {
    if (!table) return HST_INVALID_ARGUMENT;
    if (table->scope_stack_size <= 1) {
        /* Cannot exit global scope */
        return HST_INVALID_ARGUMENT;
    }

    size_t top_idx = --table->scope_stack_size;
    hst_scope_frame_t *frame = table->scope_stack[top_idx];
    size_t record_mark = table->scope_record_marks[top_idx];

    /* Invalidate resolution cache lines referencing this ScopeID (fixed 64 iterations) */
    uint32_t invalidated = hst_cache_invalidate_scope(table->cache, frame->scope_id);
    table->metrics.cache_invalidations += invalidated;

    /* Constant-time pool rewind to saved mark */
    hst_pool_rewind(table->pool, frame->pool_mark);
    table->record_count = record_mark;

    table->metrics.scope_exits++;
    return HST_OK;
}

hst_scope_id_t hst_current_scope(const hst_table_t *table) {
    if (!table || table->scope_stack_size == 0) return HST_SCOPE_ID_INVALID;
    return table->scope_stack[table->scope_stack_size - 1]->scope_id;
}

uint32_t hst_current_depth(const hst_table_t *table) {
    if (!table || table->scope_stack_size == 0) return 0;
    return table->scope_stack[table->scope_stack_size - 1]->nesting_depth;
}

hst_status_t hst_intern(hst_table_t *table, const char *name, size_t length, hst_symid_t *out_id) {
    if (!table) return HST_INVALID_ARGUMENT;
    return hst_interner_intern(table->interner, name, length, out_id);
}

hst_string_view_t hst_get_string(const hst_table_t *table, hst_symid_t id) {
    hst_string_view_t empty = {NULL, 0};
    if (!table) return empty;
    return hst_interner_get(table->interner, id);
}

static hst_status_t ensure_record_capacity(hst_table_t *table) {
    if (table->record_count >= table->record_capacity) {
        size_t new_cap = table->record_capacity * 2;
        hst_symbol_record_t *new_recs = (hst_symbol_record_t *)hst_pool_alloc_zeroed(
            table->pool, sizeof(hst_symbol_record_t) * new_cap, 8);
        if (!new_recs) return HST_OUT_OF_MEMORY;
        memcpy(new_recs, table->records, sizeof(hst_symbol_record_t) * table->record_count);
        table->records = new_recs;
        table->record_capacity = new_cap;
    }
    return HST_OK;
}

hst_status_t hst_insert(hst_table_t *table, hst_symid_t sym_id, const hst_symbol_attrs_t *attrs, hst_handle_t *out_handle) {
    if (!table || sym_id == HST_SYMID_INVALID) return HST_INVALID_ARGUMENT;
    if (table->scope_stack_size == 0) return HST_INTERNAL_ERROR;

    hst_scope_frame_t *frame = table->scope_stack[table->scope_stack_size - 1];

    uint16_t req_flags = attrs ? attrs->flags : HST_FLAG_NS_ORDINARY;
    uint16_t req_ns = req_flags & HST_FLAG_NS_MASK;
    if (req_ns == 0) req_ns = HST_FLAG_NS_ORDINARY;

    /* 1. Duplicate check in CURRENT scope matching namespace */
    uint32_t existing_handle = HST_HANDLE_INVALID;
    uint32_t probes = 0;
    hst_status_t probe_st = hst_scope_probe_ns(frame, table->records, sym_id, req_ns, &existing_handle, &probes);

    if (probe_st == HST_OK) {
        return HST_REDECLARED;
    }

    /* 2. Ensure record capacity */
    hst_status_t cap_st = ensure_record_capacity(table);
    if (cap_st != HST_OK) return cap_st;

    /* 3. Allocate handle */
    uint32_t handle = (uint32_t)table->record_count++;
    hst_symbol_record_t *rec = &table->records[handle];

    rec->sym_id = sym_id;
    rec->type_id = attrs ? attrs->type_id : 0;
    rec->scope_id = frame->scope_id;
    rec->offset = attrs ? attrs->offset : 0;
    rec->flags = req_flags;
    rec->src_line = attrs ? attrs->src_line : 0;
    rec->src_col = attrs ? attrs->src_col : 0;
    rec->reserved = 0;

    /* 4. Index in scope */
    bool promoted = false;
    bool rehashed = false;
    hst_status_t ins_st = hst_scope_insert_entry(frame, table->pool, sym_id, handle, &promoted, &rehashed);
    if (ins_st != HST_OK) {
        table->record_count--;
        return ins_st;
    }

    /* 5. Update resolution cache with the newly declared innermost handle */
    hst_cache_insert(table->cache, sym_id, frame->scope_id, handle);

    if (promoted) table->metrics.promotions_to_tier_b++;
    if (rehashed) table->metrics.tier_b_rehashes++;
    table->metrics.insert_count++;

    if (out_handle) *out_handle = handle;
    return HST_OK;
}

hst_status_t hst_lookup(hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle) {
    if (!table || sym_id == HST_SYMID_INVALID) return HST_INVALID_ARGUMENT;

    table->metrics.lookup_count++;

    /* Fast path: Direct-mapped resolution cache */
    uint32_t cached_scope = HST_SCOPE_ID_INVALID;
    uint32_t cached_handle = HST_HANDLE_INVALID;
    if (hst_cache_lookup(table->cache, sym_id, &cached_scope, &cached_handle)) {
        if (is_scope_live(table, cached_scope)) {
            table->metrics.cache_hits++;
            table->metrics.lookup_probes_total++;
            if (out_handle) *out_handle = cached_handle;
            return HST_OK;
        }
    }

    table->metrics.cache_misses++;

    /* Slow path: Walk active scope chain from innermost outward */
    for (size_t i = table->scope_stack_size; i > 0; --i) {
        hst_scope_frame_t *frame = table->scope_stack[i - 1];
        uint32_t handle = HST_HANDLE_INVALID;
        uint32_t probes = 0;
        hst_status_t st = hst_scope_probe_ns(frame, table->records, sym_id, 0, &handle, &probes);

        table->metrics.lookup_probes_total += probes;
        if (probes > table->metrics.lookup_probes_max) {
            table->metrics.lookup_probes_max = probes;
        }

        if (st == HST_OK) {
            hst_cache_insert(table->cache, sym_id, frame->scope_id, handle);
            if (out_handle) *out_handle = handle;
            return HST_OK;
        }
    }

    return HST_NOT_FOUND;
}

hst_status_t hst_lookup_current_scope(const hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle) {
    if (!table || sym_id == HST_SYMID_INVALID || table->scope_stack_size == 0) return HST_INVALID_ARGUMENT;

    hst_scope_frame_t *frame = table->scope_stack[table->scope_stack_size - 1];
    uint32_t handle = HST_HANDLE_INVALID;
    uint32_t probes = 0;
    hst_status_t st = hst_scope_probe_ns(frame, table->records, sym_id, 0, &handle, &probes);
    if (st == HST_OK && out_handle) {
        *out_handle = handle;
    }
    return st;
}

hst_status_t hst_lookup_with_flags(hst_table_t *table, hst_symid_t sym_id, uint16_t namespace_mask, hst_handle_t *out_handle) {
    if (!table || sym_id == HST_SYMID_INVALID) return HST_INVALID_ARGUMENT;
    if (namespace_mask == 0) namespace_mask = HST_FLAG_NS_ORDINARY;

    table->metrics.lookup_count++;

    for (size_t i = table->scope_stack_size; i > 0; --i) {
        hst_scope_frame_t *frame = table->scope_stack[i - 1];
        uint32_t handle = HST_HANDLE_INVALID;
        uint32_t probes = 0;
        hst_status_t st = hst_scope_probe_ns(frame, table->records, sym_id, namespace_mask, &handle, &probes);

        table->metrics.lookup_probes_total += probes;
        if (probes > table->metrics.lookup_probes_max) {
            table->metrics.lookup_probes_max = probes;
        }

        if (st == HST_OK) {
            if (out_handle) *out_handle = handle;
            return HST_OK;
        }
    }

    return HST_NOT_FOUND;
}

const hst_symbol_record_t *hst_get_record(const hst_table_t *table, hst_handle_t handle) {
    if (!table || handle >= table->record_count) return NULL;
    return &table->records[handle];
}

hst_symbol_record_t *hst_get_record_mut(hst_table_t *table, hst_handle_t handle) {
    if (!table || handle >= table->record_count) return NULL;
    return &table->records[handle];
}

size_t hst_scope_count(const hst_table_t *table) {
    return table ? table->scope_stack_size : 0;
}

size_t hst_symbol_count(const hst_table_t *table) {
    if (!table) return 0;
    size_t total = 0;
    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        total += table->scope_stack[i]->count;
    }
    return total;
}

hst_status_t hst_ordered_symbols(hst_table_t *table, hst_scope_id_t scope_id, hst_handle_t **out_handles, size_t *out_count) {
    if (!table || !out_handles || !out_count) return HST_INVALID_ARGUMENT;

    hst_scope_frame_t *target_frame = NULL;
    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        if (table->scope_stack[i]->scope_id == scope_id) {
            target_frame = table->scope_stack[i];
            break;
        }
    }

    if (!target_frame) return HST_NOT_FOUND;

    table->metrics.ordered_traversals++;
    return hst_scope_get_ordered_symbols(target_frame, table->pool, table->interner, out_handles, out_count);
}

void hst_dump_scope(const hst_table_t *table, hst_scope_id_t scope_id, FILE *stream) {
    if (!table) return;
    if (!stream) stream = stdout;

    const hst_scope_frame_t *target_frame = NULL;
    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        if (table->scope_stack[i]->scope_id == scope_id) {
            target_frame = table->scope_stack[i];
            break;
        }
    }

    if (!target_frame) {
        fprintf(stream, "Scope %u: (inactive or not found)\n", scope_id);
        return;
    }

    fprintf(stream, "Scope %u [depth=%u, tier=%s, count=%u]:\n",
            target_frame->scope_id,
            target_frame->nesting_depth,
            target_frame->tier == HST_TIER_A ? "Tier-A (vector)" : "Tier-B (hash table)",
            target_frame->count);

    if (target_frame->tier == HST_TIER_A) {
        for (uint32_t i = 0; i < target_frame->count; ++i) {
            uint32_t sid = target_frame->vector[i].sym_id;
            uint32_t h = target_frame->vector[i].handle;
            hst_string_view_t name = hst_get_string(table, sid);
            const hst_symbol_record_t *rec = hst_get_record(table, h);
            fprintf(stream, "  [%u] handle=%u, sym_id=%u, name='%.*s', type=%u, offset=%u, flags=0x%04X, line=%u, col=%u\n",
                    i, h, sid, (int)name.length, name.data ? name.data : "?",
                    rec ? rec->type_id : 0, rec ? rec->offset : 0,
                    rec ? rec->flags : 0, rec ? rec->src_line : 0, rec ? rec->src_col : 0);
        }
    } else {
        for (uint32_t i = 0; i < target_frame->capacity; ++i) {
            if (target_frame->table[i].sym_id != HST_SYMID_INVALID) {
                uint32_t sid = target_frame->table[i].sym_id;
                uint32_t h = target_frame->table[i].handle;
                hst_string_view_t name = hst_get_string(table, sid);
                const hst_symbol_record_t *rec = hst_get_record(table, h);
                fprintf(stream, "  slot[%02u] handle=%u, sym_id=%u, name='%.*s', type=%u, offset=%u, flags=0x%04X, line=%u, col=%u\n",
                        i, h, sid, (int)name.length, name.data ? name.data : "?",
                        rec ? rec->type_id : 0, rec ? rec->offset : 0,
                        rec ? rec->flags : 0, rec ? rec->src_line : 0, rec ? rec->src_col : 0);
            }
        }
    }
}

void hst_dump(const hst_table_t *table, FILE *stream) {
    if (!table) return;
    if (!stream) stream = stdout;

    fprintf(stream, "========================================================\n");
    fprintf(stream, "             HYBRID SYMBOL TABLE DUMP                  \n");
    fprintf(stream, "========================================================\n");
    fprintf(stream, "Active Scope Stack Depth: %zu\n", table->scope_stack_size);
    fprintf(stream, "Total Live Symbols:       %zu\n", hst_symbol_count(table));
    fprintf(stream, "Total Interned Names:     %zu\n", hst_interner_count(table->interner));
    fprintf(stream, "Pool Allocated:           %zu bytes\n", hst_pool_total_allocated(table->pool));
    fprintf(stream, "--------------------------------------------------------\n");

    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        hst_dump_scope(table, table->scope_stack[i]->scope_id, stream);
    }

    fprintf(stream, "--------------------------------------------------------\n");
    fprintf(stream, "Resolution Cache (64 lines):\n");
    size_t valid_cache_lines = 0;
    for (size_t i = 0; i < HST_CACHE_SIZE; ++i) {
        if (table->cache[i].sym_id != HST_SYMID_INVALID) {
            valid_cache_lines++;
            hst_string_view_t name = hst_get_string(table, table->cache[i].sym_id);
            fprintf(stream, "  line[%02zu] sym_id=%u ('%.*s') -> scope=%u, handle=%u\n",
                    i, table->cache[i].sym_id, (int)name.length, name.data ? name.data : "?",
                    table->cache[i].scope_id, table->cache[i].handle);
        }
    }
    fprintf(stream, "Valid Cache Lines: %zu / %u\n", valid_cache_lines, HST_CACHE_SIZE);
    fprintf(stream, "========================================================\n");
}

void hst_dump_dot(const hst_table_t *table, FILE *stream) {
    if (!table) return;
    if (!stream) stream = stdout;

    fprintf(stream, "digraph HybridSymbolTable {\n");
    fprintf(stream, "  rankdir=TB;\n");
    fprintf(stream, "  node [shape=record, fontname=\"Courier\", fontsize=10];\n\n");

    for (size_t i = 0; i < table->scope_stack_size; ++i) {
        const hst_scope_frame_t *frame = table->scope_stack[i];
        fprintf(stream, "  scope_%u [label=\"{Scope %u | Depth: %u | Tier: %s | Count: %u}\"];\n",
                frame->scope_id, frame->scope_id, frame->nesting_depth,
                frame->tier == HST_TIER_A ? "Tier-A" : "Tier-B", frame->count);
        if (i > 0) {
            fprintf(stream, "  scope_%u -> scope_%u [label=\"parent\"];\n",
                    frame->scope_id, table->scope_stack[i - 1]->scope_id);
        }
    }

    fprintf(stream, "}\n");
}

void hst_get_metrics(const hst_table_t *table, hst_metrics_t *out_metrics) {
    if (!table || !out_metrics) return;
    *out_metrics = table->metrics;
    out_metrics->peak_memory_bytes = hst_pool_peak_allocated(table->pool);
    out_metrics->resident_memory_bytes = hst_pool_total_allocated(table->pool);
}

void hst_reset_metrics(hst_table_t *table) {
    if (!table) return;
    hst_metrics_reset(&table->metrics);
}
