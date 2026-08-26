#include "ordered_index.h"
#include <string.h>

static int compare_syms(const hst_interner_t *interner, uint32_t a, uint32_t b) {
    if (a == b) return 0;
    if (!interner) return (a < b) ? -1 : 1;

    hst_string_view_t sa = hst_interner_get(interner, a);
    hst_string_view_t sb = hst_interner_get(interner, b);

    if (!sa.data && !sb.data) return (a < b) ? -1 : 1;
    if (!sa.data) return -1;
    if (!sb.data) return 1;

    size_t min_len = sa.length < sb.length ? sa.length : sb.length;
    int cmp = memcmp(sa.data, sb.data, min_len);
    if (cmp != 0) return cmp;
    if (sa.length < sb.length) return -1;
    if (sa.length > sb.length) return 1;
    return 0;
}

static void rb_left_rotate(hst_rb_node_t **root, hst_rb_node_t *x) {
    hst_rb_node_t *y = x->right;
    x->right = y->left;
    if (y->left != NULL) {
        y->left->parent = x;
    }
    y->parent = x->parent;
    if (x->parent == NULL) {
        *root = y;
    } else if (x == x->parent->left) {
        x->parent->left = y;
    } else {
        x->parent->right = y;
    }
    y->left = x;
    x->parent = y;
}

static void rb_right_rotate(hst_rb_node_t **root, hst_rb_node_t *y) {
    hst_rb_node_t *x = y->left;
    y->left = x->right;
    if (x->right != NULL) {
        x->right->parent = y;
    }
    x->parent = y->parent;
    if (y->parent == NULL) {
        *root = x;
    } else if (y == y->parent->right) {
        y->parent->right = x;
    } else {
        y->parent->left = x;
    }
    x->right = y;
    y->parent = x;
}

static void rb_insert_fixup(hst_rb_node_t **root, hst_rb_node_t *z) {
    while (z->parent != NULL && z->parent->color == HST_RB_RED) {
        if (z->parent->parent == NULL) break;

        if (z->parent == z->parent->parent->left) {
            hst_rb_node_t *y = z->parent->parent->right;
            if (y != NULL && y->color == HST_RB_RED) {
                z->parent->color = HST_RB_BLACK;
                y->color = HST_RB_BLACK;
                z->parent->parent->color = HST_RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->right) {
                    z = z->parent;
                    rb_left_rotate(root, z);
                }
                z->parent->color = HST_RB_BLACK;
                z->parent->parent->color = HST_RB_RED;
                rb_right_rotate(root, z->parent->parent);
            }
        } else {
            hst_rb_node_t *y = z->parent->parent->left;
            if (y != NULL && y->color == HST_RB_RED) {
                z->parent->color = HST_RB_BLACK;
                y->color = HST_RB_BLACK;
                z->parent->parent->color = HST_RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->left) {
                    z = z->parent;
                    rb_right_rotate(root, z);
                }
                z->parent->color = HST_RB_BLACK;
                z->parent->parent->color = HST_RB_RED;
                rb_left_rotate(root, z->parent->parent);
            }
        }
    }
    (*root)->color = HST_RB_BLACK;
}

static hst_status_t rb_insert(hst_rb_node_t **root,
                              hst_pool_t *pool,
                              const hst_interner_t *interner,
                              uint32_t sym_id,
                              uint32_t handle) {
    hst_rb_node_t *z = (hst_rb_node_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_rb_node_t), 8);
    if (!z) return HST_OUT_OF_MEMORY;

    z->sym_id = sym_id;
    z->handle = handle;
    z->color = HST_RB_RED;

    hst_rb_node_t *y = NULL;
    hst_rb_node_t *x = *root;

    while (x != NULL) {
        y = x;
        int cmp = compare_syms(interner, z->sym_id, x->sym_id);
        if (cmp < 0) {
            x = x->left;
        } else {
            x = x->right;
        }
    }

    z->parent = y;
    if (y == NULL) {
        *root = z;
    } else {
        int cmp = compare_syms(interner, z->sym_id, y->sym_id);
        if (cmp < 0) {
            y->left = z;
        } else {
            y->right = z;
        }
    }

    rb_insert_fixup(root, z);
    return HST_OK;
}

hst_status_t hst_scope_materialize_ordered_index(hst_scope_frame_t *frame,
                                                 hst_pool_t *pool,
                                                 const hst_interner_t *interner) {
    if (!frame || !pool) return HST_INVALID_ARGUMENT;
    if (frame->ordered_materialized) return HST_OK;

    frame->ordered_root = NULL;

    if (frame->tier == HST_TIER_A) {
        for (uint32_t i = 0; i < frame->count; ++i) {
            hst_status_t st = rb_insert(&frame->ordered_root, pool, interner,
                                        frame->vector[i].sym_id,
                                        frame->vector[i].handle);
            if (st != HST_OK) return st;
        }
    } else {
        for (uint32_t i = 0; i < frame->capacity; ++i) {
            if (frame->table[i].sym_id != HST_SYMID_INVALID) {
                hst_status_t st = rb_insert(&frame->ordered_root, pool, interner,
                                            frame->table[i].sym_id,
                                            frame->table[i].handle);
                if (st != HST_OK) return st;
            }
        }
    }

    frame->ordered_materialized = true;
    return HST_OK;
}

static void inorder_collect(const hst_rb_node_t *node, hst_handle_t *handles, size_t *idx) {
    if (!node) return;
    inorder_collect(node->left, handles, idx);
    handles[(*idx)++] = (hst_handle_t)node->handle;
    inorder_collect(node->right, handles, idx);
}

hst_status_t hst_scope_get_ordered_symbols(hst_scope_frame_t *frame,
                                           hst_pool_t *pool,
                                           const hst_interner_t *interner,
                                           hst_handle_t **out_handles,
                                           size_t *out_count) {
    if (!frame || !pool || !out_handles || !out_count) return HST_INVALID_ARGUMENT;

    hst_status_t st = hst_scope_materialize_ordered_index(frame, pool, interner);
    if (st != HST_OK) return st;

    if (frame->count == 0) {
        *out_handles = NULL;
        *out_count = 0;
        return HST_OK;
    }

    hst_handle_t *handles = (hst_handle_t *)hst_pool_alloc(pool, sizeof(hst_handle_t) * frame->count, 4);
    if (!handles) return HST_OUT_OF_MEMORY;

    size_t idx = 0;
    inorder_collect(frame->ordered_root, handles, &idx);

    *out_handles = handles;
    *out_count = idx;
    return HST_OK;
}
