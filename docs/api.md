# Hybrid Symbol Table (HST) - C11 Public API Reference

The Hybrid Symbol Table library provides a freestanding-compatible C11 API for lexical scope management, identifier interning, and symbol resolution.

Header file: `#include "hst.h"`

---

## 1. Types and Return Codes

### Status Codes (`hst_status_t`)
```c
typedef enum {
    HST_OK               =  0,  /* Operation completed successfully */
    HST_NOT_FOUND        = -1,  /* Symbol was not found in active scope hierarchy */
    HST_REDECLARED       = -2,  /* Duplicate declaration in the same lexical scope */
    HST_OUT_OF_MEMORY    = -3,  /* Memory pool allocation failed */
    HST_INVALID_ARGUMENT = -4,  /* Null pointer or invalid argument passed */
    HST_INTERNAL_ERROR   = -5   /* Inconsistent internal state */
} hst_status_t;
```

### Identifier and Handle Types
* `hst_symid_t`: 32-bit unsigned identifier index returned by the string interner.
* `hst_scope_id_t`: 32-bit monotonically increasing scope identifier.
* `hst_handle_t`: 32-bit index handle into the packed 24-byte record array.

---

## 2. Table Lifecycle Management

### `hst_create`
```c
hst_status_t hst_create(const hst_config_t *config, hst_table_t **out_table);
```
Creates and initializes a new Hybrid Symbol Table instance. Automatically opens the global scope (`ScopeID = 0`).
* `config`: Optional configuration (chunk size, initial capacities). Pass `NULL` for default parameters.
* `out_table`: Receives pointer to the created table.
* Returns `HST_OK` on success.

### `hst_destroy`
```c
void hst_destroy(hst_table_t *table);
```
Destroys the table, freeing all allocated arena chunks and pool memory in constant time.

---

## 3. Lexical Scope Management

### `hst_enter_scope`
```c
hst_status_t hst_enter_scope(hst_table_t *table, hst_scope_id_t *out_scope_id);
```
Pushes a new lexical scope onto the active scope stack. Captures the current memory pool allocation mark.
* `out_scope_id`: Optional pointer receiving the assigned `ScopeID`.

### `hst_exit_scope`
```c
hst_status_t hst_exit_scope(hst_table_t *table);
```
Pops the innermost lexical scope from the stack.
1. Sweeps the 64-entry resolution cache and invalidates lines belonging to the exited scope ($O(C)$ where $C=64$).
2. Rewinds the memory pool to the saved mark, instantly reclaiming all scope-local records, hash arrays, and trees ($O(1)$ with respect to symbol count $n$).
* Returns `HST_INVALID_ARGUMENT` if attempting to exit the global scope (`scope_count <= 1`).

### `hst_current_scope`
```c
hst_scope_id_t hst_current_scope(const hst_table_t *table);
```
Returns the `ScopeID` of the current innermost active scope.

### `hst_current_depth`
```c
uint32_t hst_current_depth(const hst_table_t *table);
```
Returns the current lexical nesting depth ($0$ for global scope).

---

## 4. Identifier Interning

### `hst_intern`
```c
hst_status_t hst_intern(hst_table_t *table, const char *name, size_t length, hst_symid_t *out_id);
```
Interns the given identifier text, returning a unique 32-bit `SymID`. If the string was previously interned, returns the existing `SymID` without duplicating storage.
* `length`: Byte length of `name`. Pass `0` to auto-compute via `strlen(name)`.

### `hst_get_string`
```c
hst_string_view_t hst_get_string(const hst_table_t *table, hst_symid_t id);
```
Retrieves the string text pointer and length for a previously interned `SymID` in $O(1)$.

---

## 5. Symbol Insertion and Lookup

### `hst_insert`
```c
hst_status_t hst_insert(hst_table_t *table, hst_symid_t sym_id, const hst_symbol_attrs_t *attrs, hst_handle_t *out_handle);
```
Inserts a new symbol declaration in the current scope:
1. Probes current scope for duplicate declaration matching namespace. Returns `HST_REDECLARED` if found.
2. Promotes Tier A to Tier B if capacity ($8$) is exceeded.
3. Allocates 24-byte record from the arena and indexes the handle.
4. Updates resolution cache with the newly declared innermost handle.
* Returns `HST_OK` and sets `*out_handle` on success.

### `hst_lookup`
```c
hst_status_t hst_lookup(hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle);
```
Resolves an identifier across the active scope stack:
1. Fast path: Probes 64-entry resolution cache ($O(1)$).
2. Slow path: Traverses active scope stack from innermost scope to global scope ($O(d)$).
3. Updates cache line on hit. Returns `HST_NOT_FOUND` if undeclared.

### `hst_lookup_current_scope`
```c
hst_status_t hst_lookup_current_scope(const hst_table_t *table, hst_symid_t sym_id, hst_handle_t *out_handle);
```
Lookups an identifier strictly within the current innermost lexical scope.

### `hst_lookup_with_flags`
```c
hst_status_t hst_lookup_with_flags(hst_table_t *table, hst_symid_t sym_id, uint16_t namespace_mask, hst_handle_t *out_handle);
```
Lookups an identifier matching a specific namespace mask (e.g., `HST_FLAG_NS_TAG`, `HST_FLAG_NS_MEMBER`, `HST_FLAG_NS_LABEL`).

---

## 6. Introspection and Utilities

### `hst_ordered_symbols`
```c
hst_status_t hst_ordered_symbols(hst_table_t *table, hst_scope_id_t scope_id, hst_handle_t **out_handles, size_t *out_count);
```
Lazily constructs the Red-Black tree ordered overlay for the target scope (if not already materialized) and outputs handles sorted alphabetically by identifier name.

### `hst_dump` / `hst_dump_scope` / `hst_dump_dot`
Emits human-readable or Graphviz DOT diagnostics of the active table state.

### `hst_get_metrics` / `hst_reset_metrics`
Retrieves or clears operational performance metrics (lookups, cache hits/misses, probes, promotions).
