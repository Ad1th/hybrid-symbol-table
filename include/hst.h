#ifndef HST_H
#define HST_H

#include "hst_types.h"
#include "hst_arena.h"
#include "hst_interner.h"
#include "hst_hash.h"
#include "hst_metrics.h"
#include "hst_scope.h"
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hst_table hst_table_t;

/* Configuration for creating a table */
typedef struct {
    size_t arena_chunk_size;          /* Default: 64 KiB */
    size_t initial_interner_slots;    /* Default: 1024 */
    size_t initial_record_capacity;   /* Default: 1024 */
    size_t initial_scope_capacity;    /* Default: 64 */
} hst_config_t;

/**
 * Creates and initializes a new Hybrid Symbol Table instance.
 * Automatically opens the global scope (ScopeID = 0).
 */
hst_status_t hst_create(const hst_config_t *config, hst_table_t **out_table);

/**
 * Destroys the table, freeing all memory in constant time via the arena pool.
 */
void hst_destroy(hst_table_t *table);

/**
 * Enters a new lexical scope (pushes onto the active scope stack).
 * Captures the pool mark for constant-time teardown on exit.
 */
hst_status_t hst_enter_scope(hst_table_t *table, hst_scope_id_t *out_scope_id);

/**
 * Exits the current innermost scope (pops from stack).
 * Rewinds the pool to the saved mark, instantly reclaiming all scope allocations,
 * and sweeps the 64-entry resolution cache to invalidate entries from the exited scope.
 */
hst_status_t hst_exit_scope(hst_table_t *table);

/**
 * Returns the ScopeID of the current innermost scope.
 */
hst_scope_id_t hst_current_scope(const hst_table_t *table);

/**
 * Returns the current lexical nesting depth (0 = global).
 */
uint32_t hst_current_depth(const hst_table_t *table);

/**
 * Interns an identifier text string, returning a unique 32-bit SymID.
 * Comparison of interned identifiers is O(1) integer comparison.
 */
hst_status_t hst_intern(hst_table_t *table, const char *name, size_t length, hst_symid_t *out_id);

/**
 * Retrieves the string text and length for an interned SymID in O(1).
 */
hst_string_view_t hst_get_string(const hst_table_t *table, hst_symid_t id);

/**
 * Inserts a new symbol declaration in the current scope.
 * 1. Probes current scope for redeclaration (same namespace/ordinary). Returns HST_REDECLARED if duplicate.
 * 2. Promotes Tier A (<=8) to Tier B (open-addressed hash table) if full.
 * 3. Allocates 24-byte record from arena.
 * 4. Indexes handle in current scope.
 * Returns HST_OK and sets *out_handle on success.
 */
hst_status_t hst_insert(hst_table_t *table, hst_symid_t sym_id, const hst_symbol_attrs_t *attrs, hst_handle_t *out_handle);

/**
 * Resolves an identifier across the active scope stack (innermost outwards).
 * 1. Checks 64-entry resolution cache.
 * 2. On miss, walks active scope stack innermost to global.
 * 3. On hit, updates resolution cache and returns handle.
 * 4. Returns HST_NOT_FOUND if undeclared.
 */
hst_status_t hst_lookup(hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle);

/**
 * Lookups an identifier strictly within the current (innermost) scope.
 */
hst_status_t hst_lookup_current_scope(const hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle);

/**
 * Lookups an identifier matching a specific namespace mask (e.g. HST_FLAG_NS_TAG).
 */
hst_status_t hst_lookup_with_flags(hst_table_t *table, hst_symid_t sym_id, uint16_t namespace_mask, hst_handle_t *out_handle);

/**
 * Returns read-only pointer to the 24-byte symbol record for a handle.
 */
const hst_symbol_record_t *hst_get_record(const hst_table_t *table, hst_handle_t handle);

/**
 * Returns mutable pointer to the 24-byte symbol record for a handle.
 */
hst_symbol_record_t *hst_get_record_mut(hst_table_t *table, hst_handle_t handle);

/**
 * Returns the number of currently active scopes on the stack.
 */
size_t hst_scope_count(const hst_table_t *table);

/**
 * Returns the total number of live symbol declarations across all active scopes.
 */
size_t hst_symbol_count(const hst_table_t *table);

/**
 * Lazily materializes the Red-Black tree ordered index for the given scope
 * (if not already built) and outputs sorted handles.
 * Caller receives an array of handles allocated in the arena (or buffer).
 */
hst_status_t hst_ordered_symbols(hst_table_t *table, hst_scope_id_t scope_id, hst_handle_t **out_handles, size_t *out_count);

/**
 * Human-readable dump of the table state, active scope stack, records, and cache.
 */
void hst_dump(const hst_table_t *table, FILE *stream);

/**
 * Human-readable dump of a specific active scope.
 */
void hst_dump_scope(const hst_table_t *table, hst_scope_id_t scope_id, FILE *stream);

/**
 * Emits Graphviz DOT diagram of the active scope hierarchy and symbol records.
 */
void hst_dump_dot(const hst_table_t *table, FILE *stream);

/**
 * Retrieves copy of operational performance metrics.
 */
void hst_get_metrics(const hst_table_t *table, hst_metrics_t *out_metrics);

/**
 * Resets all operational metrics counters.
 */
void hst_reset_metrics(hst_table_t *table);

#ifdef __cplusplus
}
#endif

#endif /* HST_H */
