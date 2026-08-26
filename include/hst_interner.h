#ifndef HST_INTERNER_H
#define HST_INTERNER_H

#include "hst_types.h"
#include "hst_arena.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hst_interner_slot {
    uint32_t hash;
    uint32_t sym_id;
} hst_interner_slot_t;

typedef struct hst_interner_entry {
    const char *data;
    uint32_t length;
} hst_interner_entry_t;

typedef struct hst_interner {
    hst_pool_t *pool;
    hst_interner_slot_t *slots;
    size_t capacity;       /* Power of 2 */
    size_t count;
    hst_interner_entry_t *entries; /* 1-based indexed by sym_id */
    size_t entry_capacity;
    size_t total_string_bytes;
} hst_interner_t;

/**
 * Creates a string interner backed by the given memory pool.
 */
hst_interner_t *hst_interner_create(hst_pool_t *pool, size_t initial_slots);

/**
 * Interns an identifier name of length `length`. If `length == 0` and `name != NULL`,
 * uses strlen(name).
 * Returns HST_OK and sets `*out_id` to the unique SymID (>= 1).
 */
hst_status_t hst_interner_intern(hst_interner_t *interner, const char *name, size_t length, hst_symid_t *out_id);

/**
 * Retrieves string view for a previously interned SymID in O(1).
 */
hst_string_view_t hst_interner_get(const hst_interner_t *interner, hst_symid_t id);

/**
 * Returns number of unique interned strings.
 */
size_t hst_interner_count(const hst_interner_t *interner);

/**
 * Returns total payload bytes of unique interned strings.
 */
size_t hst_interner_bytes_used(const hst_interner_t *interner);

#ifdef __cplusplus
}
#endif

#endif /* HST_INTERNER_H */
