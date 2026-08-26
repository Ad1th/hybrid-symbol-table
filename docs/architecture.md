# Hybrid Symbol Table for Embedded Compilers: Architecture Specification

## 1. System Overview

The **Hybrid Symbol Table (HST)** is a cache-conscious, freestanding-compatible, arena-backed symbol table with adaptive per-scope storage and constant-time scope teardown. It is designed for resource-constrained embedded compiler toolchains, interactive language servers, and whole-program analysis frameworks.

Traditional symbol tables force a binary tradeoff:
* **Linear arrays**: Cache-friendly and compact for small blocks, but degrade to $O(n)$ scan times for large scopes.
* **Balanced trees (AVL/Red-Black)**: $O(\log n)$ worst case, but scatter heavyweight nodes across the heap via individual `malloc` calls, incurring pointer-chasing and high memory overhead.
* **Chained hash tables**: $O(1)$ expected lookup, but allocate a bucket array per scope and linked nodes per symbol, degrading cache locality and requiring $O(n)$ `free()` calls on scope exit.

The Hybrid Symbol Table resolves this tradeoff by employing **runtime per-scope adaptive storage** combined with **bump-pointer region allocation** and a **direct-mapped resolution cache**.

```
                           +------------------------+
                           |   Source Identifier    |
                           +------------------------+
                                       |
                                       v
                           +------------------------+
                           |  String Interner       |  --> Unique 32-bit SymID
                           +------------------------+
                                       |
                 +---------------------+---------------------+
                 | (Fast Path)                               | (Slow Path)
                 v                                           v
    +-------------------------+                 +-------------------------+
    | 64-Entry Direct-Mapped  |                 | Innermost-Outwards      |
    | Resolution Cache        |                 | Active Scope Walk       |
    +-------------------------+                 +-------------------------+
                 |                                           |
                 +---------------------+---------------------+
                                       |
                                       v
                           +------------------------+
                           | Packed 24-Byte Record  |
                           | (Arena-Allocated)      |
                           +------------------------+
```

---

## 2. Six Cooperating Mechanisms

| Mechanism | Responsibility | Cost Removed from the Rest |
| :--- | :--- | :--- |
| **String Interner** | Maps identifier lexeme to unique 32-bit `SymID` | Eliminates `strcmp()` from lookup path; stores each string once |
| **Flat Vector (Tier A)** | Backs scopes with $\le 8$ declarations | Removes bucket array and hash computation overhead from small scopes |
| **Hash Index (Tier B)** | Open-addressed hash table with linear probing ($LF \le 0.7$) | Removes linear scan overhead from large scopes |
| **Scope Stack** | Tracks active lexical scope hierarchy & pool marks | Confines lookups to live scopes; enables $O(1)$ scope pops |
| **Memory Pool (Arena)** | Bump allocates 24-byte records, arrays, and strings | Eliminates allocator metadata headers, heap fragmentation, and $O(n)$ free loop |
| **Ordered Index** | Lazily materialized balanced Red-Black tree | Removes ordered maintenance cost from the hot insertion path |

---

## 3. Data Layout and Storage Tiers

### 3.1 Packed 24-Byte Symbol Record Layout
Symbol records contain zero pointer fields and zero embedded strings. References use 32-bit handles, halving reference size and ensuring arena relocatability.

```
Byte Offset:   0       4        8        12       16      18      20      22      24
             +-------+--------+--------+--------+-------+-------+-------+-------+
             | sym_id|type_id |scope_id| offset | flags |line_no|col_no |reservd|
             +-------+--------+--------+--------+-------+-------+-------+-------+
             |<--u32->|<--u32->|<--u32->|<--u32->|<-u16->|<-u16->|<-u16->|<-u16->|
```

`_Static_assert(sizeof(hst_symbol_record_t) == 24, "Record must be exactly 24 bytes");`

### 3.2 Adaptive Per-Scope Tiering
* **Tier A**: Flat array of 8 `(sym_id, handle)` pairs (64 bytes total). Fits in a single 64-byte L1 cache line.
* **Promotion Threshold**: On the 9th insertion ($N = 9$), the scope promotes to Tier B.
* **Tier B**: Open-addressed hash table initialized to capacity 32. Keyed on `(sym_id, scope_id)` using Fibonacci mixing:
  $$h = ((sym\_id \times 0\text{x}9\text{E}3779\text{B}1) \oplus (scope\_id \times 0\text{x}85\text{EBCA}6\text{B})) \oplus (h \gg 15)$$
* **Linear Probing**: Collision resolution with stride 1 ensures consecutive probes stay inside the already-fetched cache line.
* **Load Factor**: Capped at $0.70$. Capacity doubles upon crossing the threshold, reinserting live entries.

---

## 4. Resolution Path and Caching

1. **Resolution Cache**: Direct-mapped 64-entry cache indexed by `sym_id & 63`.
2. **Fast Path**: If `cache[sym_id & 63].sym_id == sym_id` and the recorded `scope_id` is currently active on the stack, the cached handle is returned immediately ($O(1)$).
3. **Slow Path**: If a cache miss occurs, the active scope stack is traversed from the innermost scope down to the global scope. The first matching symbol in the scope hierarchy wins (automatically implementing lexical shadowing).
4. **Cache Update**: The resolving `(sym_id, scope_id, handle)` is stored into the cache line.
5. **Scope Exit Sweep**: When a scope exits, a fixed 64-iteration sweep invalidates any cache line matching `exited_scope_id`.
