#ifndef AVL_TABLE_H
#define AVL_TABLE_H

#include "../baseline_common.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct avl_table avl_table_t;

baseline_status_t avl_table_create(avl_table_t **out_table);
void avl_table_destroy(avl_table_t *table);

baseline_status_t avl_table_enter_scope(avl_table_t *table, uint32_t *out_scope_id);
baseline_status_t avl_table_exit_scope(avl_table_t *table);

baseline_status_t avl_table_insert(avl_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle);
baseline_status_t avl_table_lookup(const avl_table_t *table, const char *name, uint32_t *out_handle);
baseline_status_t avl_table_lookup_current_scope(const avl_table_t *table, const char *name, uint32_t *out_handle);

const baseline_record_t *avl_table_get_record(const avl_table_t *table, uint32_t handle);
size_t avl_table_symbol_count(const avl_table_t *table);
size_t avl_table_scope_count(const avl_table_t *table);

#ifdef __cplusplus
}
#endif

#endif /* AVL_TABLE_H */
