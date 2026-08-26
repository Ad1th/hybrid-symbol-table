#ifndef HST_SCOPE_H
#define HST_SCOPE_H

#include "hst_types.h"
#include "hst_arena.h"
#include "hst_interner.h"
#include "hst_hash.h"
#include "hst_metrics.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Red-Black Tree Node for Lazy Ordered Index */
typedef enum {
    HST_RB_BLACK = 0,
    HST_RB_RED   = 1
} hst_rb_color_t;

typedef struct hst_rb_node {
    uint32_t sym_id;
    uint32_t handle;
    hst_rb_color_t color;
    struct hst_rb_node *left;
    struct hst_rb_node *right;
    struct hst_rb_node *parent;
} hst_rb_node_t;

/* Per-Scope Structure */
typedef struct hst_scope_frame {
    hst_scope_id_t scope_id;
    uint32_t nesting_depth;
    hst_pool_mark_t pool_mark;
    hst_scope_tier_t tier;
    uint32_t count;

    /* Tier-A Storage: 8 entries */
    hst_index_entry_t *vector;

    /* Tier-B Storage: Open-addressed hash table */
    hst_index_entry_t *table;
    uint32_t capacity;
    uint32_t mask;

    /* Lazy Ordered Index (overlay) */
    hst_rb_node_t *ordered_root;
    bool ordered_materialized;
} hst_scope_frame_t;

#ifdef __cplusplus
}
#endif

#endif /* HST_SCOPE_H */
