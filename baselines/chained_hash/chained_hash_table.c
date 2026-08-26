#include "chained_hash_table.h"
#include <stdlib.h>
#include <string.h>

#define CHAINED_HASH_INIT_BUCKETS 32u

typedef struct hash_node {
    char *name;
    uint32_t handle;
    struct hash_node *next;
} hash_node_t;

typedef struct {
    uint32_t scope_id;
    hash_node_t **buckets;
    size_t bucket_count;
    size_t count;
} chained_scope_frame_t;

struct chained_hash_table {
    baseline_record_t *records;
    size_t record_count;
    size_t record_capacity;

    chained_scope_frame_t *scopes;
    size_t scope_count;
    size_t scope_capacity;
    uint32_t next_scope_id;
};

static uint32_t str_hash(const char *str) {
    uint32_t h = 2166136261u;
    while (*str) {
        h ^= (uint8_t)(*str++);
        h *= 16777619u;
    }
    return h;
}

baseline_status_t chained_hash_table_create(chained_hash_table_t **out_table) {
    if (!out_table) return BL_INVALID_ARGUMENT;

    chained_hash_table_t *table = (chained_hash_table_t *)malloc(sizeof(chained_hash_table_t));
    if (!table) return BL_OUT_OF_MEMORY;

    table->record_capacity = 64;
    table->record_count = 0;
    table->records = (baseline_record_t *)malloc(sizeof(baseline_record_t) * table->record_capacity);
    if (!table->records) {
        free(table);
        return BL_OUT_OF_MEMORY;
    }

    table->scope_capacity = 16;
    table->scope_count = 0;
    table->scopes = (chained_scope_frame_t *)malloc(sizeof(chained_scope_frame_t) * table->scope_capacity);
    if (!table->scopes) {
        free(table->records);
        free(table);
        return BL_OUT_OF_MEMORY;
    }

    table->next_scope_id = 0;

    /* Push global scope */
    table->scopes[0].scope_id = table->next_scope_id++;
    table->scopes[0].bucket_count = CHAINED_HASH_INIT_BUCKETS;
    table->scopes[0].buckets = (hash_node_t **)calloc(CHAINED_HASH_INIT_BUCKETS, sizeof(hash_node_t *));
    if (!table->scopes[0].buckets) {
        free(table->scopes);
        free(table->records);
        free(table);
        return BL_OUT_OF_MEMORY;
    }
    table->scopes[0].count = 0;
    table->scope_count = 1;

    *out_table = table;
    return BL_OK;
}

static void free_scope_buckets(chained_scope_frame_t *frame) {
    if (!frame || !frame->buckets) return;
    for (size_t i = 0; i < frame->bucket_count; ++i) {
        hash_node_t *curr = frame->buckets[i];
        while (curr) {
            hash_node_t *next = curr->next;
            free(curr->name);
            free(curr);
            curr = next;
        }
    }
    free(frame->buckets);
    frame->buckets = NULL;
}

void chained_hash_table_destroy(chained_hash_table_t *table) {
    if (!table) return;
    for (size_t i = 0; i < table->scope_count; ++i) {
        free_scope_buckets(&table->scopes[i]);
    }
    for (size_t i = 0; i < table->record_count; ++i) {
        free(table->records[i].name);
    }
    free(table->records);
    free(table->scopes);
    free(table);
}

baseline_status_t chained_hash_table_enter_scope(chained_hash_table_t *table, uint32_t *out_scope_id) {
    if (!table) return BL_INVALID_ARGUMENT;

    if (table->scope_count >= table->scope_capacity) {
        size_t new_cap = table->scope_capacity * 2;
        chained_scope_frame_t *new_scopes = (chained_scope_frame_t *)realloc(table->scopes, sizeof(chained_scope_frame_t) * new_cap);
        if (!new_scopes) return BL_OUT_OF_MEMORY;
        table->scopes = new_scopes;
        table->scope_capacity = new_cap;
    }

    uint32_t sid = table->next_scope_id++;
    table->scopes[table->scope_count].scope_id = sid;
    table->scopes[table->scope_count].bucket_count = CHAINED_HASH_INIT_BUCKETS;
    table->scopes[table->scope_count].buckets = (hash_node_t **)calloc(CHAINED_HASH_INIT_BUCKETS, sizeof(hash_node_t *));
    if (!table->scopes[table->scope_count].buckets) return BL_OUT_OF_MEMORY;
    table->scopes[table->scope_count].count = 0;
    table->scope_count++;

    if (out_scope_id) *out_scope_id = sid;
    return BL_OK;
}

baseline_status_t chained_hash_table_exit_scope(chained_hash_table_t *table) {
    if (!table || table->scope_count <= 1) return BL_INVALID_ARGUMENT;

    chained_scope_frame_t frame = table->scopes[--table->scope_count];
    free_scope_buckets(&frame);
    return BL_OK;
}

baseline_status_t chained_hash_table_insert(chained_hash_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    chained_scope_frame_t *curr = &table->scopes[table->scope_count - 1];

    /* Duplicate check in current scope */
    uint32_t h = str_hash(name);
    size_t idx = h % curr->bucket_count;

    for (hash_node_t *node = curr->buckets[idx]; node != NULL; node = node->next) {
        if (strcmp(node->name, name) == 0) {
            uint16_t req_ns = attrs ? (attrs->flags & 0x000F) : 0x0001;
            uint16_t ex_ns = table->records[node->handle].flags & 0x000F;
            if (req_ns == 0) req_ns = 0x0001;
            if (ex_ns == 0) ex_ns = 0x0001;
            if (req_ns == ex_ns) {
                return BL_REDECLARED;
            }
        }
    }

    if (table->record_count >= table->record_capacity) {
        size_t new_cap = table->record_capacity * 2;
        baseline_record_t *new_recs = (baseline_record_t *)realloc(table->records, sizeof(baseline_record_t) * new_cap);
        if (!new_recs) return BL_OUT_OF_MEMORY;
        table->records = new_recs;
        table->record_capacity = new_cap;
    }

    uint32_t handle = (uint32_t)table->record_count++;
    baseline_record_t *rec = &table->records[handle];
    rec->name = strdup(name);
    if (!rec->name) {
        table->record_count--;
        return BL_OUT_OF_MEMORY;
    }

    rec->scope_id = curr->scope_id;
    rec->type_id = attrs ? attrs->type_id : 0;
    rec->offset = attrs ? attrs->offset : 0;
    rec->flags = attrs ? attrs->flags : 0x0001;
    rec->src_line = attrs ? attrs->src_line : 0;
    rec->src_col = attrs ? attrs->src_col : 0;

    hash_node_t *node = (hash_node_t *)malloc(sizeof(hash_node_t));
    if (!node) {
        free(rec->name);
        table->record_count--;
        return BL_OUT_OF_MEMORY;
    }

    node->name = strdup(name);
    node->handle = handle;
    node->next = curr->buckets[idx];
    curr->buckets[idx] = node;
    curr->count++;

    if (out_handle) *out_handle = handle;
    return BL_OK;
}

baseline_status_t chained_hash_table_lookup(const chained_hash_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    uint32_t h = str_hash(name);

    for (size_t i = table->scope_count; i > 0; --i) {
        const chained_scope_frame_t *curr = &table->scopes[i - 1];
        size_t idx = h % curr->bucket_count;

        for (const hash_node_t *node = curr->buckets[idx]; node != NULL; node = node->next) {
            if (strcmp(node->name, name) == 0) {
                if (out_handle) *out_handle = node->handle;
                return BL_OK;
            }
        }
    }
    return BL_NOT_FOUND;
}

baseline_status_t chained_hash_table_lookup_current_scope(const chained_hash_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name || table->scope_count == 0) return BL_INVALID_ARGUMENT;

    uint32_t h = str_hash(name);
    const chained_scope_frame_t *curr = &table->scopes[table->scope_count - 1];
    size_t idx = h % curr->bucket_count;

    for (const hash_node_t *node = curr->buckets[idx]; node != NULL; node = node->next) {
        if (strcmp(node->name, name) == 0) {
            if (out_handle) *out_handle = node->handle;
            return BL_OK;
        }
    }
    return BL_NOT_FOUND;
}

const baseline_record_t *chained_hash_table_get_record(const chained_hash_table_t *table, uint32_t handle) {
    if (!table || handle >= table->record_count) return NULL;
    return &table->records[handle];
}

size_t chained_hash_table_symbol_count(const chained_hash_table_t *table) {
    if (!table) return 0;
    size_t total = 0;
    for (size_t i = 0; i < table->scope_count; ++i) {
        total += table->scopes[i].count;
    }
    return total;
}

size_t chained_hash_table_scope_count(const chained_hash_table_t *table) {
    return table ? table->scope_count : 0;
}
