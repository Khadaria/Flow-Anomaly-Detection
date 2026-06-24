/*
 * File: main.c
 * Purpose: Entry point for the anomaly detection framework.
 * Description: Orchestrates data loading, algorithm execution, metrics collection, and results export.
 * Dependencies: common.h, algo_registry.h, metrics.h, metrics_db.h, algo_metadata_db.h, benchmark.h
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "config.h"
#include "algo_registry.h"
#include "metrics.h"
#include "metrics_db.h"
#include "algo_metadata_db.h"
#include "benchmark.h"

/* Include algorithm headers for registration */
#include "isolation_forest.h"
#include "hypercube.h"
#include "mahalanobis.h"
#include "manhattan.h"
#include "euclidean.h"
#include "holt_winters.h"
#include "epsdensity.h"

#define MAX_CSV_LINE 4096
#define MAX_RECORDS  10000

typedef struct {
    float features[MAX_FEATURES];
    int label;
} Record;

/*
 * parse_csv()
 *
 * Generic CSV parser. Assumes the last column is the label.
 */
static int parse_csv(const char* filepath, Record* records, uint32_t* out_feature_count) {
    FILE* file = fopen(filepath, "r");
    if (!file) {
        printf("[ERROR] Could not open dataset: %s\n", filepath);
        return -1;
    }

    char line[MAX_CSV_LINE];
    int row_count = 0;
    int normal_count = 0;
    int anomaly_count = 0;
    uint32_t feature_count = 0;

    /* Skip header */
    if (!fgets(line, sizeof(line), file)) {
        fclose(file);
        return 0;
    }

    while (fgets(line, sizeof(line), file)) {
        if (row_count >= MAX_RECORDS) break;

        char* token = strtok(line, ",\r\n");
        int col_idx = 0;
        
        float temp_vals[MAX_FEATURES + 1];
        while (token != NULL && col_idx < (MAX_FEATURES + 1)) {
            temp_vals[col_idx] = (float)atof(token);
            token = strtok(NULL, ",\r\n");
            col_idx++;
        }
        
        if (col_idx > 0) {
            records[row_count].label = (int)temp_vals[col_idx - 1];
            feature_count = col_idx - 1;
            for (uint32_t f = 0; f < feature_count; f++) {
                records[row_count].features[f] = temp_vals[f];
            }
            
            if (records[row_count].label == 1) anomaly_count++;
            else normal_count++;
            
            row_count++;
        }
    }

    fclose(file);
    *out_feature_count = feature_count;
    printf("[INFO] Loaded %d records (%d features). Normal: %d, Anomaly: %d\n", 
           row_count, feature_count, normal_count, anomaly_count);
    return row_count;
}

static void register_all_algorithms(void) {
    init_registry();
    register_algo("Isolation Forest", get_isolation_forest_ops());
    register_algo("Hypercube", get_hypercube_ops());
    register_algo("Mahalanobis", get_mahalanobis_ops());
    register_algo("Manhattan", get_manhattan_ops());
    register_algo("Euclidean", get_euclidean_ops());
    register_algo("Holt-Winters", get_holt_winters_ops());
    register_algo("EpsDensity", get_epsdensity_ops());
}

static void ensure_dir(const char* dir) {
#if defined(_WIN32)
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "if not exist \"%s\" mkdir \"%s\"", dir, dir);
    system(cmd);
#else
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", dir);
    system(cmd);
#endif
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: %s <dataset.csv>\n", argv[0]);
        return -1;
    }

    const char* dataset_path = argv[1];
    
    Record* records = (Record*)malloc(sizeof(Record) * MAX_RECORDS);
    if (!records) {
        printf("[ERROR] Memory allocation failed for records.\n");
        return -1;
    }

    uint32_t feature_count = 0;
    int total_rows = parse_csv(dataset_path, records, &feature_count);
    if (total_rows <= 0) {
        free(records);
        return -1;
    }

    /* Initialize central databases */
    benchmark_init();
    metrics_db_init();
    metadata_init();
    register_all_algorithms();

    uint32_t algo_count = 0;
    const algo_registry_entry_t* algos = get_registered_algos(&algo_count);

    algo_params_t global_params;
    config_init_defaults(&global_params);
    global_params.window_size = (uint32_t)(total_rows * 0.8); /* 80% burn-in */
    if (global_params.window_size == 0) global_params.window_size = 1;

    printf("\n--- Starting Anomaly Detection Framework Pipeline ---\n");

    for (uint32_t a = 0; a < algo_count; a++) {
        const char* name = algos[a].algo_name;
        const algo_ops_t* ops = &algos[a].ops;

        /* Override threshold per algorithm if needed (similar to param sweeps) */
        algo_params_t params = global_params;
        if (strcmp(name, "Isolation Forest") == 0) params.threshold = 0.55f;
        else if (strcmp(name, "Holt-Winters") == 0) params.threshold = 3.0f;
        else if (strcmp(name, "EpsDensity") == 0) params.threshold = 0.5f;
        else if (strcmp(name, "Manhattan") == 0) params.threshold = 4.0f;
        else if (strcmp(name, "Euclidean") == 0) params.threshold = 2.0f;
        else if (strcmp(name, "Mahalanobis") == 0) params.threshold = 2.0f;
        else if (strcmp(name, "Hypercube") == 0) params.threshold = 1.0f;

        void* ctx = ops->init(feature_count, &params);
        if (!ctx) continue;

        metrics_t m;
        metrics_init(&m);

        uint64_t start_time = benchmark_get_time_us();

        double total_score = 0.0;
        uint64_t actual_anomalies_detected = 0;

        for (int i = 0; i < total_rows; i++) {
            int is_anomaly = ops->detect(ctx, records[i].features, feature_count);
            float score = ops->score(ctx);
            total_score += score;

            if (i >= (int)params.window_size) {
                int actual = records[i].label;
                metrics_update(&m, is_anomaly, actual);
                if (is_anomaly && actual) actual_anomalies_detected++;
            }
        }

        uint64_t end_time = benchmark_get_time_us();
        uint64_t execution_time = end_time - start_time;

        metrics_compute(&m);
        metrics_print(&m, name);

        uint32_t model_bytes = ops->model_bytes(ctx);
        ops->destroy(ctx);

        /* Populate Metadata DB */
        algo_metadata_t meta;
        memset(&meta, 0, sizeof(algo_metadata_t));
        strncpy(meta.algo_name, name, sizeof(meta.algo_name) - 1);
        meta.feature_count = feature_count;
        meta.rows_processed = total_rows;
        meta.anomalies_detected = actual_anomalies_detected;
        meta.threshold = params.threshold;
        meta.window_size = params.window_size;
        meta.average_score = total_score / total_rows;
        meta.model_memory = model_bytes;
        metadata_add(&meta);

        /* Populate Metrics DB */
        algo_metrics_t metrics_entry;
        memset(&metrics_entry, 0, sizeof(algo_metrics_t));
        strncpy(metrics_entry.algo_name, name, sizeof(metrics_entry.algo_name) - 1);
        metrics_entry.tp = m.tp;
        metrics_entry.fp = m.fp;
        metrics_entry.tn = m.tn;
        metrics_entry.fn = m.fn;
        metrics_entry.precision = m.precision;
        metrics_entry.recall = m.recall;
        metrics_entry.f1_score = m.f1_score;
        metrics_entry.model_memory = model_bytes;
        metrics_entry.rows_processed = total_rows;
        metrics_db_add(&metrics_entry);

        /* Populate Benchmark DB */
        benchmark_stats_t bench;
        memset(&bench, 0, sizeof(benchmark_stats_t));
        strncpy(bench.algo_name, name, sizeof(bench.algo_name) - 1);
        bench.execution_time_us = execution_time;
        bench.rows_processed = total_rows;
        bench.cycles_per_update = (uint32_t)(execution_time / (total_rows > 0 ? total_rows : 1));
        bench.peak_memory = model_bytes;
        bench.model_size = model_bytes;
        bench.anomaly_count = (uint32_t)actual_anomalies_detected;
        benchmark_add(&bench);
    }

    printf("\n--- Exporting Results ---\n");
    ensure_dir("../results");

    metrics_db_save_csv("../results/metrics.csv");
    metrics_db_save_json("../results/metrics.json");
    
    metadata_save_csv("../results/algorithm_metadata.csv");
    metadata_save_json("../results/algorithm_metadata.json");
    
    benchmark_save_csv("../results/benchmark.csv");
    benchmark_save_json("../results/benchmark.json");

    printf("Results successfully exported to ../results/\n");

    free(records);
    return 0;
}
