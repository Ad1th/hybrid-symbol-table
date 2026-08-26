#ifndef BASELINE_COMMON_H
#define BASELINE_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BL_OK               =  0,
    BL_NOT_FOUND        = -1,
    BL_REDECLARED       = -2,
    BL_OUT_OF_MEMORY    = -3,
    BL_INVALID_ARGUMENT = -4
} baseline_status_t;

typedef struct {
    uint32_t type_id;
    uint32_t offset;
    uint16_t flags;
    uint16_t src_line;
    uint16_t src_col;
} baseline_attrs_t;

typedef struct {
    char *name;
    uint32_t type_id;
    uint32_t scope_id;
    uint32_t offset;
    uint16_t flags;
    uint16_t src_line;
    uint16_t src_col;
} baseline_record_t;

#ifdef __cplusplus
}
#endif

#endif /* BASELINE_COMMON_H */
