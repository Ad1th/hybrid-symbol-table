#include "hst_interner.h"
#include "hst_hash.h"
#include <string.h>
#include <stdlib.h>

#define HST_INTERNER_DEFAULT_CAPACITY 1024u
#define HST_INTERNER_LOAD_NUM 7u
#define HST_INTERNER_LOAD_DEN 10u

static hst_status_t hst_interner_grow(hst_interner_t *interner) {
    size_t new_cap = interner->capacity * 2;
    if (new_cap < interner->capacity) return HST_OUT_OF_MEMORY;

    hst_interner_slot_t *new_slots = (hst_interner_slot_t *)hst_pool_alloc_zeroed(
        interner->pool, sizeof(hst_interner_slot_t) * new_cap, 8);
    if (!new_slots) return HST_OUT_OF_MEMORY;

    size_t mask = new_cap - 1;
    for (size_t i = 0; i < interner->capacity; ++i) {
        if (interner->slots[i].sym_id != HST_SYMID_INVALID) {
            uint32_t hash = interner->slots[i].hash;
            uint32_t sym_id = interner->slots[i].sym_id;
            size_t idx = (size_t)hash & mask;
            while (new_slots[idx].sym_id != HST_SYMID_INVALID) {
                idx = (idx + 1) & mask;
            }
            new_slots[idx].hash = hash;
            new_slots[idx].sym_id = sym_id;
        }
    }

    interner->slots = new_slots;
    interner->capacity = new_cap;
    return HST_OK;
}

static hst_status_t hst_interner_grow_entries(hst_interner_t *interner) {
    size_t new_entry_cap = interner->entry_capacity * 2;
    if (new_entry_cap < interner->entry_capacity) return HST_OUT_OF_MEMORY;

    hst_interner_entry_t *new_entries = (hst_interner_entry_t *)hst_pool_alloc_zeroed(
        interner->pool, sizeof(hst_interner_entry_t) * new_entry_cap, 8);
    if (!new_entries) return HST_OUT_OF_MEMORY;

    memcpy(new_entries, interner->entries, sizeof(hst_interner_entry_t) * (interner->count + 1));
    interner->entries = new_entries;
    interner->entry_capacity = new_entry_cap;
    return HST_OK;
}

hst_interner_t *hst_interner_create(hst_pool_t *pool, size_t initial_slots) {
    if (!pool) return NULL;
    if (initial_slots < 16) initial_slots = HST_INTERNER_DEFAULT_CAPACITY;

    /* Ensure power of 2 */
    size_t cap = 16;
    while (cap < initial_slots) {
        cap <<= 1;
    }

    hst_interner_t *interner = (hst_interner_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_interner_t), 8);
    if (!interner) return NULL;

    interner->pool = pool;
    interner->capacity = cap;
    interner->count = 0;
    interner->slots = (hst_interner_slot_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_interner_slot_t) * cap, 8);
    if (!interner->slots) return NULL;

    interner->entry_capacity = cap;
    interner->entries = (hst_interner_entry_t *)hst_pool_alloc_zeroed(pool, sizeof(hst_interner_entry_t) * cap, 8);
    if (!interner->entries) return NULL;

    interner->total_string_bytes = 0;
    return interner;
}

hst_status_t hst_interner_intern(hst_interner_t *interner, const char *name, size_t length, hst_symid_t *out_id) {
    if (!interner || !name || !out_id) return HST_INVALID_ARGUMENT;
    if (length == 0) length = strlen(name);

    uint32_t hash = hst_hash_string(name, length);
    size_t mask = interner->capacity - 1;
    size_t idx = (size_t)hash & mask;

    /* Linear probe to find match or empty slot */
    while (interner->slots[idx].sym_id != HST_SYMID_INVALID) {
        if (interner->slots[idx].hash == hash) {
            uint32_t sym_id = interner->slots[idx].sym_id;
            const hst_interner_entry_t *entry = &interner->entries[sym_id];
            if (entry->length == (uint32_t)length && memcmp(entry->data, name, length) == 0) {
                *out_id = (hst_symid_t)sym_id;
                return HST_OK;
            }
        }
        idx = (idx + 1) & mask;
    }

    /* Not found: insert new string */
    /* Check load factor */
    if ((interner->count + 1) * HST_INTERNER_LOAD_DEN >= interner->capacity * HST_INTERNER_LOAD_NUM) {
        hst_status_t status = hst_interner_grow(interner);
        if (status != HST_OK) return status;
        mask = interner->capacity - 1;
        idx = (size_t)hash & mask;
        while (interner->slots[idx].sym_id != HST_SYMID_INVALID) {
            idx = (idx + 1) & mask;
        }
    }

    /* Check entry capacity */
    if (interner->count + 1 >= interner->entry_capacity) {
        hst_status_t status = hst_interner_grow_entries(interner);
        if (status != HST_OK) return status;
    }

    /* Copy string into pool memory */
    char *stored_str = (char *)hst_pool_alloc(interner->pool, length + 1, 1);
    if (!stored_str) return HST_OUT_OF_MEMORY;
    memcpy(stored_str, name, length);
    stored_str[length] = '\0';

    uint32_t new_id = (uint32_t)(++interner->count);
    interner->entries[new_id].data = stored_str;
    interner->entries[new_id].length = (uint32_t)length;

    interner->slots[idx].hash = hash;
    interner->slots[idx].sym_id = new_id;
    interner->total_string_bytes += length;

    *out_id = (hst_symid_t)new_id;
    return HST_OK;
}

hst_string_view_t hst_interner_get(const hst_interner_t *interner, hst_symid_t id) {
    hst_string_view_t view = {NULL, 0};
    if (!interner || id == HST_SYMID_INVALID || id > interner->count) {
        return view;
    }
    view.data = interner->entries[id].data;
    view.length = (size_t)interner->entries[id].length;
    return view;
}

size_t hst_interner_count(const hst_interner_t *interner) {
    return interner ? interner->count : 0;
}

size_t hst_interner_bytes_used(const hst_interner_t *interner) {
    return interner ? interner->total_string_bytes : 0;
}
