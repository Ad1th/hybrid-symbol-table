#include "avl_table.h"
#include <stdlib.h>
#include <string.h>

typedef struct avl_node {
    char *name;
    uint32_t handle;
    int height;
    struct avl_node *left;
    struct avl_node *right;
} avl_node_t;

typedef struct {
    uint32_t scope_id;
    avl_node_t *root;
    size_t count;
} avl_scope_frame_t;

struct avl_table {
    baseline_record_t *records;
    size_t record_count;
    size_t record_capacity;

    avl_scope_frame_t *scopes;
    size_t scope_count;
    size_t scope_capacity;
    uint32_t next_scope_id;
};

static int avl_max(int a, int b) {
    return (a > b) ? a : b;
}

static int avl_height(const avl_node_t *node) {
    return node ? node->height : 0;
}

static int avl_balance_factor(const avl_node_t *node) {
    return node ? (avl_height(node->left) - avl_height(node->right)) : 0;
}

static avl_node_t *avl_rotate_right(avl_node_t *y) {
    avl_node_t *x = y->left;
    avl_node_t *t2 = x->right;

    x->right = y;
    y->left = t2;

    y->height = avl_max(avl_height(y->left), avl_height(y->right)) + 1;
    x->height = avl_max(avl_height(x->left), avl_height(x->right)) + 1;

    return x;
}

static avl_node_t *avl_rotate_left(avl_node_t *x) {
    avl_node_t *y = x->right;
    avl_node_t *t2 = y->left;

    y->left = x;
    x->right = t2;

    x->height = avl_max(avl_height(x->left), avl_height(x->right)) + 1;
    y->height = avl_max(avl_height(y->left), avl_height(y->right)) + 1;

    return y;
}

static avl_node_t *avl_insert_node(avl_node_t *node, const char *name, uint32_t handle, bool *out_duplicate) {
    if (!node) {
        avl_node_t *new_node = (avl_node_t *)malloc(sizeof(avl_node_t));
        if (!new_node) return NULL;
        new_node->name = strdup(name);
        new_node->handle = handle;
        new_node->height = 1;
        new_node->left = NULL;
        new_node->right = NULL;
        return new_node;
    }

    int cmp = strcmp(name, node->name);
    if (cmp < 0) {
        node->left = avl_insert_node(node->left, name, handle, out_duplicate);
    } else if (cmp > 0) {
        node->right = avl_insert_node(node->right, name, handle, out_duplicate);
    } else {
        *out_duplicate = true;
        return node;
    }

    node->height = 1 + avl_max(avl_height(node->left), avl_height(node->right));
    int balance = avl_balance_factor(node);

    /* Left Left Case */
    if (balance > 1 && strcmp(name, node->left->name) < 0) {
        return avl_rotate_right(node);
    }

    /* Right Right Case */
    if (balance < -1 && strcmp(name, node->right->name) > 0) {
        return avl_rotate_left(node);
    }

    /* Left Right Case */
    if (balance > 1 && strcmp(name, node->left->name) > 0) {
        node->left = avl_rotate_left(node->left);
        return avl_rotate_right(node);
    }

    /* Right Left Case */
    if (balance < -1 && strcmp(name, node->right->name) < 0) {
        node->right = avl_rotate_right(node->right);
        return avl_rotate_left(node);
    }

    return node;
}

static const avl_node_t *avl_search(const avl_node_t *node, const char *name) {
    if (!node) return NULL;
    int cmp = strcmp(name, node->name);
    if (cmp == 0) return node;
    if (cmp < 0) return avl_search(node->left, name);
    return avl_search(node->right, name);
}

static void avl_free_tree(avl_node_t *node) {
    if (!node) return;
    avl_free_tree(node->left);
    avl_free_tree(node->right);
    free(node->name);
    free(node);
}

baseline_status_t avl_table_create(avl_table_t **out_table) {
    if (!out_table) return BL_INVALID_ARGUMENT;

    avl_table_t *table = (avl_table_t *)malloc(sizeof(avl_table_t));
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
    table->scopes = (avl_scope_frame_t *)malloc(sizeof(avl_scope_frame_t) * table->scope_capacity);
    if (!table->scopes) {
        free(table->records);
        free(table);
        return BL_OUT_OF_MEMORY;
    }

    table->next_scope_id = 0;

    /* Push global scope */
    table->scopes[0].scope_id = table->next_scope_id++;
    table->scopes[0].root = NULL;
    table->scopes[0].count = 0;
    table->scope_count = 1;

    *out_table = table;
    return BL_OK;
}

void avl_table_destroy(avl_table_t *table) {
    if (!table) return;
    for (size_t i = 0; i < table->scope_count; ++i) {
        avl_free_tree(table->scopes[i].root);
    }
    for (size_t i = 0; i < table->record_count; ++i) {
        free(table->records[i].name);
    }
    free(table->records);
    free(table->scopes);
    free(table);
}

baseline_status_t avl_table_enter_scope(avl_table_t *table, uint32_t *out_scope_id) {
    if (!table) return BL_INVALID_ARGUMENT;

    if (table->scope_count >= table->scope_capacity) {
        size_t new_cap = table->scope_capacity * 2;
        avl_scope_frame_t *new_scopes = (avl_scope_frame_t *)realloc(table->scopes, sizeof(avl_scope_frame_t) * new_cap);
        if (!new_scopes) return BL_OUT_OF_MEMORY;
        table->scopes = new_scopes;
        table->scope_capacity = new_cap;
    }

    uint32_t sid = table->next_scope_id++;
    table->scopes[table->scope_count].scope_id = sid;
    table->scopes[table->scope_count].root = NULL;
    table->scopes[table->scope_count].count = 0;
    table->scope_count++;

    if (out_scope_id) *out_scope_id = sid;
    return BL_OK;
}

baseline_status_t avl_table_exit_scope(avl_table_t *table) {
    if (!table || table->scope_count <= 1) return BL_INVALID_ARGUMENT;

    avl_scope_frame_t frame = table->scopes[--table->scope_count];
    avl_free_tree(frame.root);
    return BL_OK;
}

baseline_status_t avl_table_insert(avl_table_t *table, const char *name, const baseline_attrs_t *attrs, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    avl_scope_frame_t *curr = &table->scopes[table->scope_count - 1];

    /* Check duplicate in current scope */
    const avl_node_t *found = avl_search(curr->root, name);
    if (found) {
        uint16_t req_ns = attrs ? (attrs->flags & 0x000F) : 0x0001;
        uint16_t ex_ns = table->records[found->handle].flags & 0x000F;
        if (req_ns == 0) req_ns = 0x0001;
        if (ex_ns == 0) ex_ns = 0x0001;
        if (req_ns == ex_ns) {
            return BL_REDECLARED;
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

    bool duplicate = false;
    curr->root = avl_insert_node(curr->root, name, handle, &duplicate);
    curr->count++;

    if (out_handle) *out_handle = handle;
    return BL_OK;
}

baseline_status_t avl_table_lookup(const avl_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name) return BL_INVALID_ARGUMENT;

    for (size_t i = table->scope_count; i > 0; --i) {
        const avl_node_t *node = avl_search(table->scopes[i - 1].root, name);
        if (node) {
            if (out_handle) *out_handle = node->handle;
            return BL_OK;
        }
    }
    return BL_NOT_FOUND;
}

baseline_status_t avl_table_lookup_current_scope(const avl_table_t *table, const char *name, uint32_t *out_handle) {
    if (!table || !name || table->scope_count == 0) return BL_INVALID_ARGUMENT;

    const avl_node_t *node = avl_search(table->scopes[table->scope_count - 1].root, name);
    if (node) {
        if (out_handle) *out_handle = node->handle;
        return BL_OK;
    }
    return BL_NOT_FOUND;
}

const baseline_record_t *avl_table_get_record(const avl_table_t *table, uint32_t handle) {
    if (!table || handle >= table->record_count) return NULL;
    return &table->records[handle];
}

size_t avl_table_symbol_count(const avl_table_t *table) {
    if (!table) return 0;
    size_t total = 0;
    for (size_t i = 0; i < table->scope_count; ++i) {
        total += table->scopes[i].count;
    }
    return total;
}

size_t avl_table_scope_count(const avl_table_t *table) {
    return table ? table->scope_count : 0;
}
