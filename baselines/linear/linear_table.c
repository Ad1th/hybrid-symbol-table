#include "linear_table.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t scope_id;
    size_t start_index;
} linear_scope_frame_t;

struct linear_table {
    baseline_record_t *records;
    size_t record_count;
    size_t record_capacity;

    linear_scope_frame_t *scopes;
    size_t scope_count;
    size_t scope_capacity;
    uint32_t next_scope_id;
};

baseline_status_t linear_table_create(linear_table_t **out_table) {
    if (!out_table) return BL_INVALID_ARGUMENT;

    linear_table_t *table = (linear_table_t *)malloc(sizeof(linear_table_t));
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
    table->scopes = (linear_scope_frame_t *)malloc(sizeof(linear_scope_frame_t) * table->scope_capacity);
    if (!table->scopes) {
        free(table->records);
        free(table);
        return BL_OUT_OF_MEMORY;
    }

    table->next_scope_id = 0;

    /* Push global scope */
    table->scopes[0].scope_id = table->next_scope_id++;
    table->scopes[0].start_index = 0;
    table->scope_count = 1;

    *out_table = table;
    return BL_OK;
}

void linear_table_destroy(linear_table_t *table) {
    if (!table) return;
    for (size_t i = 0; i < table->record_count; ++i) {
        free(table->records[i].name);
    }
    free(table->records);
    free(table->scopes);
    free(table);
}

baseline_status_t linear_table_enter_scope(linear_table_t *table, uint32_t *out_scope_id) {
    if (!table) return BL_INVALID_ARGUMENT;

    if (table->scope_count >= table->scope_capacity) {
        size_t new_cap = table->scope_capacity * 2;
        linear_scope_frame_t *new_scopes = (linear_scope_frame_t *)realloc(table->scopes, sizeof(linear_scope_frame_t) * new_cap);
        if (!new_scopes) return BL_OUT_OF_MEMORY;
        table->scopes = new_scopes;
        table->scope_capacity = new_cap;
    }

    uint32_t sid = table->next_scope_id++;
    table->scopes[table->scope_count].scope_id = sid;
    table->scopes[table->scope_count].start_index = table->record_count;
    table->scope_count++;

    if (out_scope_id) *out_scope_id = sid;
    return BL_OK;
}

baseline_status_t linear_table_exit_scope(linear_table_t *table) {
    if (!table || table->scope_count <= 1) return BL_INVALID_ARGUMENT;

    linear_scope_frame_t frame = table->scopes[--table->scope_count];
    for (size_t i = frame.start_index; i < table->record_count; ++i) {
        free(table->records[i].name);
    }
    table->record_count = frame.start_index;
    return BL_OK;
}

baseline_status_t linear_table_insert(linear_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    linear_scope_frame_t *curr = &table->scopes[table->scope_count - 1];

    /* Duplicate check in current scope */
    for (size_t i = curr->start_index; i < table->record_count; ++i) {
        if (strcmp(table->records[i].name, name) == 0) {
            uint16_t req_ns = attrs ? (attrs->flags & 0x000F) : 0x0001;
            uint16_t ex_ns = table->records[i].flags & 0x000F;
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

    if (out_handle) *out_handle = handle;
    return BL_OK;
}

baseline_status_t linear_table_lookup(const linear_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    /* Scan backwards from most recent symbol */
    for (size_t i = table->record_count; i > 0; --i) {
        if (strcmp(table->records[i - 1].name, name) == 0) {
            if (out_handle) *out_handle = (uint32_t)(i - 1);
            return BL_OK;
        }
    }
    return BL_NOT_FOUND;
}

baseline_status_t linear_table_lookup_current_scope(const linear_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name || table->scope_count == 0) return BL_INVALID_ARGUMENT;

    const linear_scope_frame_t *curr = &table->scopes[table->scope_count - 1];
    for (size_t i = table->record_count; i > curr->start_index; --i) {
        if (strcmp(table->records[i - 1].name, name) == 0) {
            if (out_handle) *out_handle = (uint32_t)(i - 1);
            return BL_OK;
        }
    }
    return BL_NOT_FOUND;
}

const baseline_record_t *linear_table_get_record(const linear_table_t *table, uint32_t handle) {
    if (!table || handle >= table->record_count) return NULL;
    return &table->records[handle];
}

size_t linear_table_symbol_count(const linear_table_t *table) {
    return table ? table->record_count : 0;
}

size_t linear_table_scope_count(const linear_table_t *table) {
    return table ? table->scope_count : 0;
}
