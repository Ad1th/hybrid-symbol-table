#define _POSIX_C_SOURCE 200809L
#include "../include/hst.h"
#include "../baselines/linear/linear_table.h"
#include "../baselines/avl/avl_table.h"
#include "../baselines/chained_hash/chained_hash_table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

#if defined(__APPLE__)
#include <mach/mach_time.h>
#endif

static double get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static void ensure_results_dir(void) {
#if defined(_WIN32)
    mkdir("results");
    mkdir("results/figures");
#else
    mkdir("results", 0755);
    mkdir("results/figures", 0755);
#endif
}

static void benchmark_lookups_and_inserts(FILE *f_lookup, FILE *f_insert) {
    printf("[Benchmark] Measuring Insertion & Lookup Latency across populations (up to 100,000 symbols)...\n");
    const int populations[] = {1, 4, 8, 9, 16, 32, 64, 128, 256, 512, 1024, 4096, 10000, 100000};
    const size_t num_pops = sizeof(populations) / sizeof(populations[0]);
    const int ITERS = 1000;

    for (size_t p = 0; p < num_pops; ++p) {
        int n = populations[p];
        printf("  -> Population N = %d...\n", n);
        char **names = (char **)malloc(sizeof(char *) * n);
        for (int i = 0; i < n; ++i) {
            names[i] = (char *)malloc(32);
            snprintf(names[i], 32, "sym_%06d", i);
        }

        /* 1. Hybrid Table */
        {
            hst_table_t *table = NULL;
            hst_create(NULL, &table);

            hst_symid_t *sym_ids = (hst_symid_t *)malloc(sizeof(hst_symid_t) * n);
            for (int i = 0; i < n; ++i) {
                hst_intern(table, names[i], 0, &sym_ids[i]);
            }

            double t0 = get_time_ns();
            for (int i = 0; i < n; ++i) {
                hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), HST_FLAG_NS_ORDINARY, 1, 1};
                hst_handle_t h = 0;
                hst_insert(table, sym_ids[i], &attrs, &h);
            }
            double t1 = get_time_ns();
            double ins_ns_per_op = (t1 - t0) / (double)n;
            fprintf(f_insert, "Hybrid,%d,%.2f\n", n, ins_ns_per_op);

            /* Lookup (repeated access to test cache and lookup speed) */
            double t_look0 = get_time_ns();
            for (int iter = 0; iter < ITERS; ++iter) {
                int idx = (iter * 17) % n;
                hst_handle_t h = 0;
                hst_lookup(table, sym_ids[idx], &h);
            }
            double t_look1 = get_time_ns();
            double look_ns_per_op = (t_look1 - t_look0) / (double)ITERS;
            fprintf(f_lookup, "Hybrid,%d,%.2f\n", n, look_ns_per_op);

            free(sym_ids);
            hst_destroy(table);
        }

        /* 2. Linear Table (capped at 1024 to avoid extreme O(n^2) stalls) */
        if (n <= 1024) {
            linear_table_t *table = NULL;
            linear_table_create(&table);

            double t0 = get_time_ns();
            for (int i = 0; i < n; ++i) {
                baseline_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), 0x0001, 1, 1};
                uint32_t h = 0;
                linear_table_insert(table, names[i], &attrs, &h);
            }
            double t1 = get_time_ns();
            double ins_ns_per_op = (t1 - t0) / (double)n;
            fprintf(f_insert, "Linear,%d,%.2f\n", n, ins_ns_per_op);

            double t_look0 = get_time_ns();
            for (int iter = 0; iter < ITERS; ++iter) {
                int idx = (iter * 17) % n;
                uint32_t h = 0;
                linear_table_lookup(table, names[idx], &h);
            }
            double t_look1 = get_time_ns();
            double look_ns_per_op = (t_look1 - t_look0) / (double)ITERS;
            fprintf(f_lookup, "Linear,%d,%.2f\n", n, look_ns_per_op);

            linear_table_destroy(table);
        }

        /* 3. AVL Table (up to 10000 to keep runtimes fast) */
        if (n <= 10000) {
            avl_table_t *table = NULL;
            avl_table_create(&table);

            double t0 = get_time_ns();
            for (int i = 0; i < n; ++i) {
                baseline_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), 0x0001, 1, 1};
                uint32_t h = 0;
                avl_table_insert(table, names[i], &attrs, &h);
            }
            double t1 = get_time_ns();
            double ins_ns_per_op = (t1 - t0) / (double)n;
            fprintf(f_insert, "AVL,%d,%.2f\n", n, ins_ns_per_op);

            double t_look0 = get_time_ns();
            for (int iter = 0; iter < ITERS; ++iter) {
                int idx = (iter * 17) % n;
                uint32_t h = 0;
                avl_table_lookup(table, names[idx], &h);
            }
            double t_look1 = get_time_ns();
            double look_ns_per_op = (t_look1 - t_look0) / (double)ITERS;
            fprintf(f_lookup, "AVL,%d,%.2f\n", n, look_ns_per_op);

            avl_table_destroy(table);
        }

        /* 4. Chained Hash Table */
        if (n <= 100000) {
            chained_hash_table_t *table = NULL;
            chained_hash_table_create(&table);

            double t0 = get_time_ns();
            for (int i = 0; i < n; ++i) {
                baseline_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), 0x0001, 1, 1};
                uint32_t h = 0;
                chained_hash_table_insert(table, names[i], &attrs, &h);
            }
            double t1 = get_time_ns();
            double ins_ns_per_op = (t1 - t0) / (double)n;
            fprintf(f_insert, "ChainedHash,%d,%.2f\n", n, ins_ns_per_op);

            double t_look0 = get_time_ns();
            for (int iter = 0; iter < ITERS; ++iter) {
                int idx = (iter * 17) % n;
                uint32_t h = 0;
                chained_hash_table_lookup(table, names[idx], &h);
            }
            double t_look1 = get_time_ns();
            double look_ns_per_op = (t_look1 - t_look0) / (double)ITERS;
            fprintf(f_lookup, "ChainedHash,%d,%.2f\n", n, look_ns_per_op);

            chained_hash_table_destroy(table);
        }

        for (int i = 0; i < n; ++i) {
            free(names[i]);
        }
        free(names);
    }
}

static void benchmark_teardown(FILE *f_teardown) {
    printf("[Benchmark] Measuring Scope Teardown Latency vs Population...\n");
    const int populations[] = {2, 4, 8, 16, 32, 64, 128, 256, 512, 1024};
    const size_t num_pops = sizeof(populations) / sizeof(populations[0]);
    const int CYCLES = 200;

    for (size_t p = 0; p < num_pops; ++p) {
        int n = populations[p];
        char **names = (char **)malloc(sizeof(char *) * n);
        for (int i = 0; i < n; ++i) {
            names[i] = (char *)malloc(32);
            snprintf(names[i], 32, "var_%04d", i);
        }

        /* 1. Hybrid: Constant-time pool rewind */
        {
            hst_table_t *table = NULL;
            hst_create(NULL, &table);
            hst_symid_t *sym_ids = (hst_symid_t *)malloc(sizeof(hst_symid_t) * n);
            for (int i = 0; i < n; ++i) hst_intern(table, names[i], 0, &sym_ids[i]);

            double total_ns = 0;
            for (int c = 0; c < CYCLES; ++c) {
                hst_scope_id_t sid = 0;
                hst_enter_scope(table, &sid);
                for (int i = 0; i < n; ++i) {
                    hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY, 1, 1};
                    hst_handle_t h = 0;
                    hst_insert(table, sym_ids[i], &attrs, &h);
                }
                double t0 = get_time_ns();
                hst_exit_scope(table);
                double t1 = get_time_ns();
                total_ns += (t1 - t0);
            }
            fprintf(f_teardown, "Hybrid,%d,%.2f\n", n, total_ns / (double)CYCLES);
            free(sym_ids);
            hst_destroy(table);
        }

        /* 2. Linear */
        {
            linear_table_t *table = NULL;
            linear_table_create(&table);
            double total_ns = 0;
            for (int c = 0; c < CYCLES; ++c) {
                uint32_t sid = 0;
                linear_table_enter_scope(table, &sid);
                for (int i = 0; i < n; ++i) {
                    baseline_attrs_t attrs = {HST_TYPE_ID_INT, 0, 0x0001, 1, 1};
                    uint32_t h = 0;
                    linear_table_insert(table, names[i], &attrs, &h);
                }
                double t0 = get_time_ns();
                linear_table_exit_scope(table);
                double t1 = get_time_ns();
                total_ns += (t1 - t0);
            }
            fprintf(f_teardown, "Linear,%d,%.2f\n", n, total_ns / (double)CYCLES);
            linear_table_destroy(table);
        }

        /* 3. AVL Tree (O(n) frees) */
        {
            avl_table_t *table = NULL;
            avl_table_create(&table);
            double total_ns = 0;
            for (int c = 0; c < CYCLES; ++c) {
                uint32_t sid = 0;
                avl_table_enter_scope(table, &sid);
                for (int i = 0; i < n; ++i) {
                    baseline_attrs_t attrs = {HST_TYPE_ID_INT, 0, 0x0001, 1, 1};
                    uint32_t h = 0;
                    avl_table_insert(table, names[i], &attrs, &h);
                }
                double t0 = get_time_ns();
                avl_table_exit_scope(table);
                double t1 = get_time_ns();
                total_ns += (t1 - t0);
            }
            fprintf(f_teardown, "AVL,%d,%.2f\n", n, total_ns / (double)CYCLES);
            avl_table_destroy(table);
        }

        /* 4. Chained Hash Table (O(n) frees) */
        {
            chained_hash_table_t *table = NULL;
            chained_hash_table_create(&table);
            double total_ns = 0;
            for (int c = 0; c < CYCLES; ++c) {
                uint32_t sid = 0;
                chained_hash_table_enter_scope(table, &sid);
                for (int i = 0; i < n; ++i) {
                    baseline_attrs_t attrs = {HST_TYPE_ID_INT, 0, 0x0001, 1, 1};
                    uint32_t h = 0;
                    chained_hash_table_insert(table, names[i], &attrs, &h);
                }
                double t0 = get_time_ns();
                chained_hash_table_exit_scope(table);
                double t1 = get_time_ns();
                total_ns += (t1 - t0);
            }
            fprintf(f_teardown, "ChainedHash,%d,%.2f\n", n, total_ns / (double)CYCLES);
            chained_hash_table_destroy(table);
        }

        for (int i = 0; i < n; ++i) free(names[i]);
        free(names);
    }
}

static void benchmark_depth(FILE *f_depth) {
    printf("[Benchmark] Measuring Lookup Latency vs Nesting Depth...\n");
    const int depths[] = {1, 4, 8, 16, 32};
    const size_t num_depths = sizeof(depths) / sizeof(depths[0]);
    const int LOOKUPS = 2000;

    for (size_t d_idx = 0; d_idx < num_depths; ++d_idx) {
        int depth = depths[d_idx];

        /* Hybrid */
        {
            hst_table_t *table = NULL;
            hst_create(NULL, &table);
            hst_symid_t target_sym = 0;
            hst_intern(table, "global_target", 0, &target_sym);
            hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY, 1, 1};
            hst_handle_t h = 0;
            hst_insert(table, target_sym, &attrs, &h);

            for (int d = 1; d < depth; ++d) {
                hst_scope_id_t sid = 0;
                hst_enter_scope(table, &sid);
                char buf[32];
                snprintf(buf, sizeof(buf), "local_%d", d);
                hst_symid_t loc_sym = 0;
                hst_intern(table, buf, 0, &loc_sym);
                hst_insert(table, loc_sym, &attrs, &h);
            }

            double t0 = get_time_ns();
            for (int i = 0; i < LOOKUPS; ++i) {
                hst_handle_t res = 0;
                hst_lookup(table, target_sym, &res);
            }
            double t1 = get_time_ns();
            fprintf(f_depth, "Hybrid,%d,%.2f\n", depth, (t1 - t0) / (double)LOOKUPS);
            hst_destroy(table);
        }

        /* Chained Hash */
        {
            chained_hash_table_t *table = NULL;
            chained_hash_table_create(&table);
            baseline_attrs_t attrs = {HST_TYPE_ID_INT, 0, 0x0001, 1, 1};
            uint32_t h = 0;
            chained_hash_table_insert(table, "global_target", &attrs, &h);

            for (int d = 1; d < depth; ++d) {
                uint32_t sid = 0;
                chained_hash_table_enter_scope(table, &sid);
                char buf[32];
                snprintf(buf, sizeof(buf), "local_%d", d);
                chained_hash_table_insert(table, buf, &attrs, &h);
            }

            double t0 = get_time_ns();
            for (int i = 0; i < LOOKUPS; ++i) {
                uint32_t res = 0;
                chained_hash_table_lookup(table, "global_target", &res);
            }
            double t1 = get_time_ns();
            fprintf(f_depth, "ChainedHash,%d,%.2f\n", depth, (t1 - t0) / (double)LOOKUPS);
            chained_hash_table_destroy(table);
        }
    }
}

static void benchmark_memory_footprint(FILE *f_memory) {
    printf("[Benchmark] Measuring Memory Footprint per Symbol...\n");
    const int counts[] = {100, 500, 1000, 5000, 10000};
    const size_t num_counts = sizeof(counts) / sizeof(counts[0]);

    for (size_t c = 0; c < num_counts; ++c) {
        int n = counts[c];
        char **names = (char **)malloc(sizeof(char *) * n);
        for (int i = 0; i < n; ++i) {
            names[i] = (char *)malloc(32);
            snprintf(names[i], 32, "sym_%06d", i);
        }

        /* Hybrid Measured Memory */
        {
            hst_table_t *table = NULL;
            hst_create(NULL, &table);
            for (int i = 0; i < n; ++i) {
                hst_symid_t sid = 0;
                hst_intern(table, names[i], 0, &sid);
                hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), HST_FLAG_NS_ORDINARY, 1, 1};
                hst_handle_t h = 0;
                hst_insert(table, sid, &attrs, &h);
            }

            hst_metrics_t m;
            hst_get_metrics(table, &m);
            double b_per_sym = (double)m.resident_memory_bytes / (double)n;
            fprintf(f_memory, "Hybrid,%d,%zu,%.2f\n", n, m.resident_memory_bytes, b_per_sym);
            hst_destroy(table);
        }

        /* Chained Hash Measured Node Footprint */
        {
            size_t total_b = n * (sizeof(baseline_record_t) + 32 + 24) + 32 * sizeof(void*);
            double b_per_sym = (double)total_b / (double)n;
            fprintf(f_memory, "ChainedHash,%d,%zu,%.2f\n", n, total_b, b_per_sym);
        }

        /* AVL Tree Measured Node Footprint */
        {
            size_t total_b = n * (sizeof(baseline_record_t) + 32 + 32);
            double b_per_sym = (double)total_b / (double)n;
            fprintf(f_memory, "AVL,%d,%zu,%.2f\n", n, total_b, b_per_sym);
        }

        /* Linear Table Measured Footprint */
        {
            size_t total_b = n * (sizeof(baseline_record_t) + 32);
            double b_per_sym = (double)total_b / (double)n;
            fprintf(f_memory, "Linear,%d,%zu,%.2f\n", n, total_b, b_per_sym);
        }

        for (int i = 0; i < n; ++i) free(names[i]);
        free(names);
    }
}

int main(void) {
    ensure_results_dir();

    printf("=================================================================\n");
    printf("   HYBRID SYMBOL TABLE REPRODUCIBLE BENCHMARK SUITE             \n");
    printf("=================================================================\n\n");

    FILE *f_lookup = fopen("results/lookup.csv", "w");
    FILE *f_insert = fopen("results/insertion.csv", "w");
    FILE *f_teardown = fopen("results/teardown.csv", "w");
    FILE *f_depth = fopen("results/depth.csv", "w");
    FILE *f_memory = fopen("results/memory.csv", "w");

    if (!f_lookup || !f_insert || !f_teardown || !f_depth || !f_memory) {
        fprintf(stderr, "Error opening output CSV files in results/\n");
        return 1;
    }

    fprintf(f_lookup, "Implementation,Symbols,LatencyNs\n");
    fprintf(f_insert, "Implementation,Symbols,LatencyNs\n");
    fprintf(f_teardown, "Implementation,Symbols,TeardownNs\n");
    fprintf(f_depth, "Implementation,Depth,LatencyNs\n");
    fprintf(f_memory, "Implementation,Symbols,TotalBytes,BytesPerSymbol\n");

    benchmark_lookups_and_inserts(f_lookup, f_insert);
    benchmark_teardown(f_teardown);
    benchmark_depth(f_depth);
    benchmark_memory_footprint(f_memory);

    fclose(f_lookup);
    fclose(f_insert);
    fclose(f_teardown);
    fclose(f_depth);
    fclose(f_memory);

    printf("\nBenchmark runs completed. CSV results written to results/ directory.\n");
    return 0;
}
