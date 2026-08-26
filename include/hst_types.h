#ifndef HST_TYPES_H
#define HST_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Status / Return Codes */
typedef enum {
    HST_OK               =  0,
    HST_NOT_FOUND        = -1,
    HST_REDECLARED       = -2,
    HST_OUT_OF_MEMORY    = -3,
    HST_INVALID_ARGUMENT = -4,
    HST_INTERNAL_ERROR   = -5
} hst_status_t;

/* Identifier ID (1-based, 0 = invalid) */
typedef uint32_t hst_symid_t;
#define HST_SYMID_INVALID 0u

/* Scope ID (monotonically increasing, 0 = global) */
typedef uint32_t hst_scope_id_t;
#define HST_SCOPE_ID_INVALID 0xFFFFFFFFu

/* Symbol Record Handle (0-based index into record array, UINT32_MAX = invalid) */
typedef uint32_t hst_handle_t;
#define HST_HANDLE_INVALID 0xFFFFFFFFu

/* Type ID (Index into type table or encoded type) */
typedef uint32_t hst_type_id_t;
#define HST_TYPE_ID_UNKNOWN 0u
#define HST_TYPE_ID_INT     1u
#define HST_TYPE_ID_CHAR    2u
#define HST_TYPE_ID_FLOAT   3u
#define HST_TYPE_ID_VOID    4u
#define HST_TYPE_ID_PTR     0x1000u
#define HST_TYPE_ID_STRUCT  0x2000u

/* Storage Tiers */
typedef enum {
    HST_TIER_A = 0, /* Flat array (<= 8 entries) */
    HST_TIER_B = 1  /* Open-addressed hash table */
} hst_scope_tier_t;

#define HST_TIER_A_MAX          8u
#define HST_TIER_B_INIT_CAP     32u
#define HST_TIER_B_MAX_LOAD_NUM 7u
#define HST_TIER_B_MAX_LOAD_DEN 10u /* 0.7 max load factor */

#define HST_CACHE_SIZE          64u
#define HST_CACHE_MASK          63u

#define HST_ARENA_CHUNK_SIZE    (64u * 1024u) /* 64 KiB */

/* Namespace Masks & Flags (16-bit packed) */
#define HST_FLAG_NS_MASK        0x000Fu
#define HST_FLAG_NS_ORDINARY    0x0001u /* Variables, functions, typedefs, enum constants */
#define HST_FLAG_NS_TAG         0x0002u /* Struct/union/enum tags */
#define HST_FLAG_NS_MEMBER      0x0004u /* Struct/union members */
#define HST_FLAG_NS_LABEL       0x0008u /* Goto labels */

#define HST_FLAG_KIND_MASK      0x00F0u
#define HST_FLAG_KIND_VAR       0x0010u
#define HST_FLAG_KIND_FUNC      0x0020u
#define HST_FLAG_KIND_TYPE      0x0030u
#define HST_FLAG_KIND_PARAM     0x0040u
#define HST_FLAG_KIND_TAG       0x0050u
#define HST_FLAG_KIND_MEMBER    0x0060u
#define HST_FLAG_KIND_LABEL     0x0070u

#define HST_FLAG_SC_MASK        0x0F00u
#define HST_FLAG_SC_AUTO        0x0100u
#define HST_FLAG_SC_STATIC      0x0200u
#define HST_FLAG_SC_EXTERN      0x0300u
#define HST_FLAG_SC_TYPEDEF     0x0400u

#define HST_FLAG_INITIALIZED    0x1000u
#define HST_FLAG_REFERENCED     0x2000u
#define HST_FLAG_DEFINED        0x4000u
#define HST_FLAG_CONST          0x8000u

/* Packed 24-byte Symbol Record */
#pragma pack(push, 1)
typedef struct {
    uint32_t sym_id;    /* 0: Interned identifier index */
    uint32_t type_id;   /* 4: Type table index */
    uint32_t scope_id;  /* 8: Owning scope ID */
    uint32_t offset;    /* 12: Frame offset / static addr / struct offset */
    uint16_t flags;     /* 16: Storage class, kind, namespace, flags */
    uint16_t src_line;  /* 18: Declaration line */
    uint16_t src_col;   /* 20: Declaration column */
    uint16_t reserved;  /* 22: Reserved padding / type qualifiers */
} hst_symbol_record_t;
#pragma pack(pop)

_Static_assert(sizeof(hst_symbol_record_t) == 24, "hst_symbol_record_t must be exactly 24 bytes");
_Static_assert(offsetof(hst_symbol_record_t, sym_id) == 0, "sym_id offset must be 0");
_Static_assert(offsetof(hst_symbol_record_t, type_id) == 4, "type_id offset must be 4");
_Static_assert(offsetof(hst_symbol_record_t, scope_id) == 8, "scope_id offset must be 8");
_Static_assert(offsetof(hst_symbol_record_t, offset) == 12, "offset offset must be 12");
_Static_assert(offsetof(hst_symbol_record_t, flags) == 16, "flags offset must be 16");
_Static_assert(offsetof(hst_symbol_record_t, src_line) == 18, "src_line offset must be 18");
_Static_assert(offsetof(hst_symbol_record_t, src_col) == 20, "src_col offset must be 20");
_Static_assert(offsetof(hst_symbol_record_t, reserved) == 22, "reserved offset must be 22");

/* Attributes structure used on insertion */
typedef struct {
    uint32_t type_id;
    uint32_t offset;
    uint16_t flags;
    uint16_t src_line;
    uint16_t src_col;
} hst_symbol_attrs_t;

/* String View for non-copy string access */
typedef struct {
    const char *data;
    size_t length;
} hst_string_view_t;

/* Memory pool mark for LIFO rewind */
typedef struct {
    size_t chunk_index;
    size_t chunk_offset;
    size_t total_allocated;
} hst_pool_mark_t;

/* Index entry in Tier-A vector and Tier-B open-addressed table */
typedef struct {
    uint32_t sym_id;
    uint32_t handle;
} hst_index_entry_t;

/* Direct-mapped resolution cache entry */
typedef struct {
    uint32_t sym_id;
    uint32_t scope_id;
    uint32_t handle;
} hst_cache_entry_t;

#ifdef __cplusplus
}
#endif

#endif /* HST_TYPES_H */
