# Hybrid Symbol Table - Algorithms & Complexity Analysis

## 1. Algorithmic Pseudocode

### 1.1 Scope Entry
```
function hst_enter_scope(table):
    frame            <- push(table.scope_stack)
    frame.scope_id   <- table.next_scope_id++
    frame.pool_mark  <- pool_current_top(table.pool)
    frame.tier       <- TIER_A
    frame.count      <- 0
    frame.vector     <- pool_alloc(table.pool, 8 * sizeof(entry))
    frame.ordered    <- NULL
    return frame.scope_id
```
**Complexity**: $O(1)$. Single bump allocation of 64 bytes; no bucket array allocation or hashing.

---

### 1.2 Insertion
```
function hst_insert(table, sym_id, attrs):
    frame <- top(table.scope_stack)

    // 1. Duplicate check in current scope
    if scope_probe(frame, sym_id) != NOT_FOUND:
        return ERR_REDECLARED

    // 2. Adaptive promotion check
    if frame.tier == TIER_A and frame.count == 8:
        promote_to_hash(table, frame)

    // 3. Allocate and populate 24-byte record from arena
    handle          <- alloc_record_handle(table)
    rec             <- table.records[handle]
    rec.sym_id      <- sym_id
    rec.scope_id    <- frame.scope_id
    rec.type_id     <- attrs.type_id
    rec.offset      <- attrs.offset
    rec.flags       <- attrs.flags
    rec.src_line    <- attrs.line
    rec.src_col     <- attrs.col

    // 4. Index in scope
    if frame.tier == TIER_A:
        frame.vector[frame.count] <- (sym_id, handle)
    else:
        slot <- probe_free_slot(frame.table, mix(sym_id, frame.scope_id))
        frame.table[slot] <- (sym_id, handle)

    frame.count++
    cache[sym_id & 63] <- (sym_id, frame.scope_id, handle)
    return handle
```
**Complexity**: Amortized $O(1)$. Worst-case $O(n)$ strictly on the 9th insertion triggering promotion.

---

### 1.3 Resolution & Lookup
```
function hst_lookup(table, sym_id):
    // Fast path: direct-mapped resolution cache
    line <- table.cache[sym_id & 63]
    if line.sym_id == sym_id and scope_is_live(table, line.scope_id):
        return line.handle

    // Slow path: innermost-outwards active chain walk
    for frame in reverse(table.scope_stack):
        handle <- scope_probe(frame, sym_id)
        if handle != NOT_FOUND:
            table.cache[sym_id & 63] <- (sym_id, frame.scope_id, handle)
            return handle

    return NOT_FOUND
```
**Complexity**: $O(1)$ on resolution cache hit; $O(d)$ active chain walk on miss ($d \le 16$).

---

### 1.4 Scope Exit (Constant-Time Teardown)
```
function hst_exit_scope(table):
    frame <- pop(table.scope_stack)

    // Invalidate cache lines referencing this ScopeID
    for line in table.cache:
        if line.scope_id == frame.scope_id:
            line.sym_id <- INVALID

    // Constant-time memory pool rewind
    pool_rewind(table.pool, frame.pool_mark)
```
**Complexity**: $O(C)$ where $C = 64$ is the fixed cache size ($O(1)$ with respect to scope symbol count $n$).

---

## 2. Complexity Comparison Table

| Operation | Linear Table | AVL Tree | Chained Hash | Hybrid Symbol Table (Avg) | Hybrid Symbol Table (Worst) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Insert** | $O(n)$ | $O(\log n)$ | $O(1)$ | $O(1)$ amortized | $O(n)$ on promotion |
| **Lookup (same scope)** | $O(n)$ | $O(\log n)$ | $O(1)$ | $O(1)$ expected | $O(n)$ full cluster |
| **Lookup (depth $d$)** | $O(d \cdot n)$ | $O(d \log n)$ | $O(d)$ | $O(1)$ cached, $O(d)$ uncached | $O(d \cdot n)$ |
| **Update Attributes** | $O(n)$ | $O(\log n)$ | $O(1)$ | $O(1)$ | $O(1)$ |
| **Delete One Symbol** | $O(n)$ | $O(\log n)$ | $O(1)$ | Unsupported | Unsupported |
| **Enter Scope** | $O(1)$ | $O(1)$ | $O(1)$ | $O(1)$ | $O(1)$ |
| **Exit Scope** | $O(n_s)$ | $O(n_s)$ | $O(n_s)$ | **$O(1)$ in $n_s$** ($O(64)$) | **$O(1)$ in $n_s$** |
| **Ordered Traversal** | $O(n \log n)$ | $O(n)$ | $O(n \log n)$ | $O(n)$ if built, $O(n \log n)$ first | $O(n \log n)$ |
