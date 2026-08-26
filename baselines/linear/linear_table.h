#ifndef LINEAR_TABLE_H
#define LINEAR_TABLE_H

#include "../baseline_common.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct linear_table linear_table_t;

baseline_status_t linear_table_create(linear_table_t **out_table);
void linear_table_destroy(linear_table_t *table);

baseline_status_t linear_table_enter_scope(linear_table_t *table, uint32_t *out_scope_id);
baseline_status_t linear_table_exit_scope(linear_table_t *table);

baseline_status_t linear_table_insert(linear_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle);
baseline_status_t linear_table_lookup(const linear_table_t *table, const char *name, uint32_t *out_handle);
baseline_status_t linear_table_lookup_current_scope(const linear_table_t *table, const char *name, uint32_t *out_handle);

const baseline_record_t *linear_table_get_record(const linear_table_t *table, uint32_t handle);
size_t linear_table_symbol_count(const linear_table_t *table);
size_t linear_table_scope_count(const linear_table_t *table);

#ifdef __cplusplus
}
#endif

#endif /* LINEAR_TABLE_H */
