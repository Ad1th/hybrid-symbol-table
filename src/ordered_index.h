#ifndef HST_ORDERED_INDEX_H
#define HST_ORDERED_INDEX_H

#include "hst_types.h"
#include "hst_scope.h"
#include "hst_arena.h"
#include "hst_interner.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the Red-Black tree over the scope's symbols if not already materialized.
 */
hst_status_t hst_scope_materialize_ordered_index(hst_scope_frame_t *frame,
                                                 hst_pool_t *pool,
                                                 const hst_interner_t *interner);

/**
 * Traverses the ordered index in-order, returning an array of handles sorted by identifier string.
 */
hst_status_t hst_scope_get_ordered_symbols(hst_scope_frame_t *frame,
                                           hst_pool_t *pool,
                                           const hst_interner_t *interner,
                                           hst_handle_t **out_handles,
                                           size_t *out_count);

#ifdef __cplusplus
}
#endif

#endif /* HST_ORDERED_INDEX_H */
