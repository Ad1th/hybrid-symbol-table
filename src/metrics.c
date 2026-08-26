#include "hst_metrics.h"
#include <string.h>

void hst_metrics_reset(hst_metrics_t *metrics) {
    if (!metrics) return;
    memset(metrics, 0, sizeof(hst_metrics_t));
}

void hst_metrics_dump(const hst_metrics_t *metrics, FILE *stream) {
    if (!metrics) return;
    if (!stream) stream = stdout;

    double hit_rate = 0.0;
    uint64_t total_cache_lookups = metrics->cache_hits + metrics->cache_misses;
    if (total_cache_lookups > 0) {
        hit_rate = ((double)metrics->cache_hits / (double)total_cache_lookups) * 100.0;
    }

    double avg_probes = 0.0;
    if (metrics->lookup_count > 0) {
        avg_probes = (double)metrics->lookup_probes_total / (double)metrics->lookup_count;
    }

    fprintf(stream, "=== Hybrid Symbol Table Operational Metrics ===\n");
    fprintf(stream, "Lookups Total:           %llu\n", (unsigned long long)metrics->lookup_count);
    fprintf(stream, "Probes Total:            %llu (avg: %.2f, max: %llu)\n",
            (unsigned long long)metrics->lookup_probes_total,
            avg_probes,
            (unsigned long long)metrics->lookup_probes_max);
    fprintf(stream, "Resolution Cache Hits:   %llu\n", (unsigned long long)metrics->cache_hits);
    fprintf(stream, "Resolution Cache Misses: %llu\n", (unsigned long long)metrics->cache_misses);
    fprintf(stream, "Cache Hit Rate:          %.2f%%\n", hit_rate);
    fprintf(stream, "Cache Invalidations:     %llu\n", (unsigned long long)metrics->cache_invalidations);
    fprintf(stream, "Insertions Total:        %llu\n", (unsigned long long)metrics->insert_count);
    fprintf(stream, "Tier-B Promotions:       %llu\n", (unsigned long long)metrics->promotions_to_tier_b);
    fprintf(stream, "Tier-B Rehashes:         %llu\n", (unsigned long long)metrics->tier_b_rehashes);
    fprintf(stream, "Scope Entries:           %llu\n", (unsigned long long)metrics->scope_entries);
    fprintf(stream, "Scope Exits:             %llu\n", (unsigned long long)metrics->scope_exits);
    fprintf(stream, "Ordered Traversals:      %llu\n", (unsigned long long)metrics->ordered_traversals);
    fprintf(stream, "Peak Pool Allocated:     %zu bytes (%.2f KiB)\n",
            metrics->peak_memory_bytes, (double)metrics->peak_memory_bytes / 1024.0);
    fprintf(stream, "Current Live Allocated:  %zu bytes (%.2f KiB)\n",
            metrics->resident_memory_bytes, (double)metrics->resident_memory_bytes / 1024.0);
    fprintf(stream, "===============================================\n");
}
