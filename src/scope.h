#ifndef HST_SCOPE_INTERNAL_H
#define HST_SCOPE_INTERNAL_H

#include "hst_scope.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

hst_scope_frame_t *hst_scope_create(hst_pool_t *pool, hst_scope_id_t scope_id, uint32_t depth, hst_pool_mark_t mark);

hst_status_t hst_scope_probe(const hst_scope_frame_t *frame,
                             uint32_t sym_id,
                             uint32_t *out_handle,
                             uint32_t *out_probes);

hst_status_t hst_scope_probe_ns(const hst_scope_frame_t *frame,
                                const hst_symbol_record_t *records,
                                uint32_t sym_id,
                                uint16_t namespace_mask,
                                uint32_t *out_handle,
                                uint32_t *out_probes);

hst_status_t hst_scope_promote_to_tier_b(hst_scope_frame_t *frame, hst_pool_t *pool);

hst_status_t hst_scope_insert_entry(hst_scope_frame_t *frame,
                                    hst_pool_t *pool,
                                    uint32_t sym_id,
                                    uint32_t handle,
                                    bool *out_promoted,
                                    bool *out_rehashed);

#ifdef __cplusplus
}
#endif

#endif /* HST_SCOPE_INTERNAL_H */
