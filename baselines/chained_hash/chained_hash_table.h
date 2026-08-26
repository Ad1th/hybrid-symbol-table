#ifndef CHAINED_HASH_TABLE_H
#define CHAINED_HASH_TABLE_H

#include "../baseline_common.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct chained_hash_table chained_hash_table_t;

baseline_status_t chained_hash_table_create(chained_hash_table_t **out_table);
void chained_hash_table_destroy(chained_hash_table_t *table);

baseline_status_t chained_hash_table_enter_scope(chained_hash_table_t *table, uint32_t *out_scope_id);
baseline_status_t chained_hash_table_exit_scope(chained_hash_table_t *table);

baseline_status_t chained_hash_table_insert(chained_hash_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle);
baseline_status_t chained_hash_table_lookup(const chained_hash_table_t *table, const char *name, uint32_t *out_handle);
baseline_status_t chained_hash_table_lookup_current_scope(const chained_hash_table_t *table, const char *name, uint32_t *out_handle);

const baseline_record_t *chained_hash_table_get_record(const chained_hash_table_t *table, uint32_t handle);
size_t chained_hash_table_symbol_count(const chained_hash_table_t *table);
size_t chained_hash_table_scope_count(const chained_hash_table_t *table);

#ifdef __cplusplus
}
#endif

#endif /* CHAINED_HASH_TABLE_H */
