#ifndef HST_CACHE_H
#define HST_CACHE_H

#include "hst_types.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void hst_cache_init(hst_cache_entry_t *cache);
bool hst_cache_lookup(const hst_cache_entry_t *cache, uint32_t sym_id, uint32_t *out_scope_id, uint32_t *out_handle);
void hst_cache_insert(hst_cache_entry_t *cache, uint32_t sym_id, uint32_t scope_id, uint32_t handle);
uint32_t hst_cache_invalidate_scope(hst_cache_entry_t *cache, uint32_t scope_id);
void hst_cache_clear(hst_cache_entry_t *cache);

#ifdef __cplusplus
}
#endif

#endif /* HST_CACHE_H */
