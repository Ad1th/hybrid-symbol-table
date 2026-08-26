#ifndef HST_METRICS_H
#define HST_METRICS_H

#include "hst_types.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t lookup_count;
    uint64_t lookup_probes_total;
    uint64_t lookup_probes_max;
    uint64_t cache_hits;
    uint64_t cache_misses;
    uint64_t cache_invalidations;
    uint64_t insert_count;
    uint64_t promotions_to_tier_b;
    uint64_t tier_b_rehashes;
    uint64_t scope_entries;
    uint64_t scope_exits;
    uint64_t ordered_traversals;
    size_t   peak_memory_bytes;
    size_t   resident_memory_bytes;
} hst_metrics_t;

void hst_metrics_reset(hst_metrics_t *metrics);
void hst_metrics_dump(const hst_metrics_t *metrics, FILE *stream);

#ifdef __cplusplus
}
#endif

#endif /* HST_METRICS_H */
