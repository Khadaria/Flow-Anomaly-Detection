/******************************************************************************
 * File: main.c
 *
 * Purpose:
 * Main entry point for the HPE Flow Anomaly Detection benchmarking suite.
 * Provides a command-line interface (CLI) to load datasets, configure
 * algorithm hyperparameters, execute anomaly detection benchmarks, and
 * output the results in either a human-readable or CSV format.
 ******************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "datasets/dataset_loader.h"
#include "benchmark/benchmark.h"
#include "metrics/metrics.h"
#include "algos/euclidean.h"
#include "algos/manhattan.h"
#include "algos/mahalanobis.h"
#include "algos/holt_winters.h"
#include "algos/iforest.h"
#include "algos/copod.h"
#include "algos/rrcf.h"
#include "algos/page_hinkley.h"
#include "algos/bloom.h"
#include "algos/adwin.h"
#include "algos/cusum.h"
#include "algos/kmeans.h"
#include "algos/reservoir.h"
#include "algos/cms.h"
#include "algos/ewma.h"
#include "utils/timer.h"
/*=========================================================
                Utility Functions
=========================================================*/

/*
 * clear_stdin()
 *
 * Clears the standard input stream until a newline or EOF is encountered.
 * 
 * Used to flush the input buffer after reading formatted inputs (like integers)
 * to prevent trailing newlines from interfering with subsequent string reads.
 *
 * Parameters:
 *   None
 *
 * Return:
 *   None
 */
static void clear_stdin() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

/*=========================================================
                Reporting Functions
=========================================================*/

/*
 * print_report()
 *
 * Prints a human-readable summary of the benchmark metrics to stdout.
 * Outputs resource utilization (memory, CPU, latency), detection delays,
 * and statistical performance metrics (accuracy, F1-score, etc.).
 *
 * Parameters:
 *   algo_name - Name of the evaluated algorithm.
 *   res       - Pointer to the BenchmarkResult structure.
 *   m         - Pointer to the Metrics structure.
 *
 * Return:
 *   None
 */
static void print_report(const char *algo_name, const BenchmarkResult *res, const Metrics *m) {
    printf("\n==================================================\n");
    printf("%s Benchmark Results\n", algo_name);
    printf("==================================================\n\n");
    
    printf("%-32s Value\n", "Metric");
    printf("--------------------------------------------------\n");
    
    printf("%-32s %.1f KB\n", "Model memory", (double)res->model_memory_bytes / 1024.0);
    printf("%-32s %.1f KB\n", "Peak heap", (double)res->peak_heap_bytes / 1024.0);
    printf("%-32s %.2f ms\n", "Execution time", res->total_runtime_ms);
    printf("%-32s %lld\n",get_counter_name(),res->cpu_cycles_total);
    printf("%-32s %lld\n",strcmp(get_counter_name(), "CPU cycles") == 0 ?"Cycles / update" :"Ticks / update",res->cpu_cycles_per_sample);
    printf("%-32s %.1f ns\n", "Latency", res->latency_ns_per_sample);
    printf("%-32s %zu\n\n", "Rows processed", res->rows_processed);
    
    printf("%-32s %zu rows\n", "Detection delay (spike)", m->detection_delay_spike);
    printf("%-32s %zu rows\n\n", "Detection delay (drift)", m->detection_delay_drift);
    
    printf("%-32s %zu\n", "True Positives", m->TP);
    printf("%-32s %zu\n", "False Positives", m->FP);
    printf("%-32s %zu\n", "False Negatives", m->FN);
    printf("%-32s %zu\n\n", "True Negatives", m->TN);
    
    printf("%-32s %.3f\n", "Precision", m->precision);
    printf("%-32s %.3f\n", "Recall", m->recall);
    printf("%-32s %.3f\n", "Accuracy", m->accuracy);
    printf("%-32s %.3f\n", "Specificity", m->specificity);
    printf("%-32s %.3f\n\n", "F1 Score", m->f1_score);
    
    printf("%-32s %.3f\n", "False Alarm Rate", m->false_alarm_rate);
    printf("%-32s %.3f\n\n", "Balanced Accuracy", m->balanced_accuracy);
    
    const char *stability = "Good";
    if (m->f1_score > 0.9) stability = "Excellent";
    else if (m->f1_score < 0.7) stability = "Poor";
    
    printf("%-32s %s\n", "Overall Stability", stability);
    
    printf("==================================================\n\n");
}

/*
 * print_csv_row()
 *
 * Prints the benchmark metrics in a comma-separated values (CSV) format.
 * This is used for automated testing scripts (`test_all.ps1`) to parse
 * and plot the results programmatically.
 *
 * Parameters:
 *   dataset   - Name of the dataset evaluated.
 *   algo_name - Name of the evaluated algorithm.
 *   res       - Pointer to the BenchmarkResult structure.
 *   m         - Pointer to the Metrics structure.
 *
 * Return:
 *   None
 */
static void print_csv_row(const char *dataset, const char *algo_name, const BenchmarkResult *res, const Metrics *m) {
    // CSV Header format:
    // Dataset,Algorithm,Threshold,TP,FP,TN,FN,Accuracy,Precision,Recall,F1_Score,Latency_ms,CPU_us,Peak_RAM_KB,Disk_IO_Bytes
    double latency_ms = res->predict_time_ms / (double)res->rows_processed;
    double cpu_us = latency_ms * 1000.0;
    double peak_ram_kb = (double)res->peak_heap_bytes / 1024.0;
    
    printf("%s,%s,%.4f,%zu,%zu,%zu,%zu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f,0\n",
           dataset, algo_name, res->best_threshold,
           m->TP, m->FP, m->TN, m->FN,
           m->accuracy, m->precision, m->recall, m->f1_score,
           latency_ms, cpu_us, peak_ram_kb);
}

/*=========================================================
                Main Entry Point
=========================================================*/

/*
 * main()
 *
 * Drives the anomaly detection framework. 
 *
 * Workflow:
 *   1. Parse command-line arguments to determine execution mode (Interactive vs CSV).
 *   2. Select the anomaly detection algorithm.
 *   3. Select and load the target dataset.
 *   4. Prompt for or parse algorithm hyperparameters.
 *   5. Execute the selected algorithm against the dataset via `run_benchmark`.
 *   6. Output the calculated performance and resource metrics.
 *
 * Parameters:
 *   argc - Argument count.
 *   argv - Argument vector. If argc >= 3, runs in headless CSV mode
 *          where argv[1] = algorithm choice, argv[2] = dataset choice.
 *
 * Return:
 *   0 on success, non-zero on failure.
 */
int main(int argc, char **argv) {
    // Seed the random number generator for any stochastic algorithms 
    // (e.g., Isolation Forest, Reservoir Sampling, K-Means).
    srand(42);
    
    int is_csv_mode = 0;
    int algo_choice = -1;
    int ds_choice = -1;
    const algo_interface_t *selected_algo = NULL;
    AlgorithmConfig config = {0};
    
    if (argc >= 3) {
        is_csv_mode = 1;
        algo_choice = atoi(argv[1]);
        ds_choice = atoi(argv[2]);
    } else {
        printf("======================================\n");
    printf(" Flow Anomaly Detection Benchmark\n");
    printf("======================================\n\n");
    
    printf("Available Algorithms\n\n");
    printf("1. Euclidean\n");
    printf("2. Manhattan\n");
    printf("3. Mahalanobis\n");
    printf("4. Holt-Winters\n");
    printf("5. Isolation Forest\n");
    printf("6. COPOD\n");
    printf("7. RRCF\n");
    printf("8. Page-Hinkley\n");
    printf("9. Bloom Filter\n");
    printf("10. ADWIN\n");
    printf("11. CUSUM\n");
    printf("12. K-Means\n");
    printf("13. Reservoir Sampling\n");
    printf("14. Count-Min Sketch\n");
    printf("15. EWMA\n\n");
    
    printf("Select algorithm:\n> ");
    algo_choice = -1;
    if (scanf("%d", &algo_choice) != 1) {
        printf("Invalid input.\n");
        return 1;
    }
    clear_stdin();
    }
    
    switch (algo_choice) {
        case 1: selected_algo = &algo_euclidean; break;
        case 2: selected_algo = &algo_manhattan; break;
        case 3: selected_algo = &algo_mahalanobis; break;
        case 4: selected_algo = &algo_holt_winters; break;
        case 5: selected_algo = &algo_iforest; break;
        case 6: selected_algo = &copod_interface; break;
        case 7: selected_algo = &rrcf_interface; break;
        case 8: selected_algo = &page_hinkley_interface; break;
        case 9: selected_algo = &bloom_interface; break;
        case 10: selected_algo = &adwin_algo; break;
        case 11: selected_algo = &cusum_algo; break;
        case 12: selected_algo = &kmeans_algo; break;
        case 13: selected_algo = &reservoir_algo; break;
        case 14: selected_algo = &cms_algo; break;
        case 15: selected_algo = &ewma_algo; break;
        default:
            if (!is_csv_mode) printf("Invalid algorithm selection.\n");
            return 1;
    }
    
    if (!is_csv_mode) {
        printf("\nDataset\n\n");
        printf("1. Flow Dataset (datasets/balanced_flowspecific_20k.csv)\n");
        printf("2. Time Series Dataset (datasets/balanced_timeseries.csv)\n\n");
        printf("Select:\n> ");
        
        ds_choice = -1;
        if (scanf("%d", &ds_choice) != 1) {
            printf("Invalid input.\n");
            return 1;
        }
        clear_stdin();
    }
    
    const char *ds_path = NULL;
    if (ds_choice == 1) ds_path = "datasets/balanced_flowspecific_20k.csv";
    else if (ds_choice == 2) ds_path = "datasets/balanced_timeseries.csv";
    else {
        printf("Invalid dataset selection.\n");
        return 1;
    }
    
    if (!is_csv_mode) {
        printf("\nConfigure Hyperparameters (Press Enter for default)\n\n");
    }
    char input[256] = {0};
    
    if (algo_choice == 1) { // Euclidean
        if (!is_csv_mode) {
            printf("Threshold [default 2.0]:\n> ");
            if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        }
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.euclid.threshold = 2.0f;
        else config.euclid.threshold = (float)atof(input);
        
    } else if (algo_choice == 2) { // Manhattan
        printf("Threshold [default 5.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.manhattan.threshold = 5.0f;
        else config.manhattan.threshold = (float)atof(input);
        
    } else if (algo_choice == 3) { // Mahalanobis
        printf("Threshold [default 1.5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.mahalanobis.threshold = 1.5f;
        else config.mahalanobis.threshold = (float)atof(input);
        
        printf("Epsilon [default 1e-6]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.mahalanobis.eps = 1e-6f;
        else config.mahalanobis.eps = (float)atof(input);
        
    } else if (algo_choice == 4) { // Holt-Winters
        printf("Threshold [default 0.5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.holt_winters.threshold = 0.5f;
        else config.holt_winters.threshold = (float)atof(input);
        
        printf("Alpha [default 0.2]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.holt_winters.alpha = 0.2f;
        else config.holt_winters.alpha = (float)atof(input);
        
        printf("Beta [default 0.1]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.holt_winters.beta = 0.1f;
        else config.holt_winters.beta = (float)atof(input);
        
        printf("Signal (0=Byte Rate, 1=Pkt Rate) [default 0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.holt_winters.current_hw_signal = HW_SIGNAL_BYTE_RATE;
        else config.holt_winters.current_hw_signal = atoi(input) == 1 ? HW_SIGNAL_PKT_RATE : HW_SIGNAL_BYTE_RATE;
        
    } else if (algo_choice == 5) { // IForest
        printf("Threshold [default 0.6]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.iforest.threshold = 0.6f;
        else config.iforest.threshold = (float)atof(input);
        
        printf("Number of Trees [default 100]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.iforest.num_trees = 100;
        else config.iforest.num_trees = (size_t)atoi(input);
        
        printf("Subsample Size [default 256]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.iforest.subsample_size = 256;
        else config.iforest.subsample_size = (size_t)atoi(input);
    } else if (algo_choice == 6) { // COPOD
        printf("Max Rows [default 100000]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.copod.max_rows = 100000;
        else config.copod.max_rows = atoi(input);
        
        printf("Percentile [default 95]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.copod.percentile = 95;
        else config.copod.percentile = atoi(input);
        
        config.copod.debug_rows = 10;
        
    } else if (algo_choice == 7) { // RRCF
        printf("Number of Trees [default 50]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.rrcf.num_trees = 50;
        else config.rrcf.num_trees = atoi(input);
        
        printf("Threshold [default 10.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) {
            config.rrcf.threshold_high = 10.0;
            config.rrcf.threshold = 10.0;
            config.rrcf.threshold_low = 5.0;
        } else {
            config.rrcf.threshold_high = atof(input);
            config.rrcf.threshold = atof(input);
            config.rrcf.threshold_low = atof(input) / 2.0;
        }
        
        printf("Anomaly Window [default 5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.rrcf.anomaly_window = 5;
        else config.rrcf.anomaly_window = atoi(input);
        
        config.rrcf.debug_rows = 10;
        
    } else if (algo_choice == 8) { // Page-Hinkley
        printf("Min Instances [default 30]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ph.min_instances = 30;
        else config.ph.min_instances = atoi(input);
        
        printf("Threshold [default 50.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ph.threshold = 50.0;
        else config.ph.threshold = atof(input);
        
        printf("Alpha [default 0.99]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ph.alpha = 0.99;
        else config.ph.alpha = atof(input);
        
        printf("Delta [default 0.005]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ph.delta = 0.005;
        else config.ph.delta = atof(input);
        
        config.ph.debug_rows = 10;
    } else if (algo_choice == 9) { // Bloom Filter
        // no-op
    } else if (algo_choice == 10) { // ADWIN
        printf("Delta [default 0.002]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.adwin.delta = 0.002;
        else config.adwin.delta = atof(input);
        
        printf("Threshold [default 1.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.adwin.threshold = 1.0f;
        else config.adwin.threshold = (float)atof(input);
    } else if (algo_choice == 11) { // CUSUM
        printf("Threshold [default 5.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.cusum.threshold = 5.0;
        else config.cusum.threshold = atof(input);
        
        printf("Drift [default 0.05]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.cusum.drift = 0.05;
        else config.cusum.drift = atof(input);
    } else if (algo_choice == 12) { // K-Means
        printf("K (clusters) [default 2]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.kmeans.k = 2;
        else config.kmeans.k = atoi(input);
        
        printf("Warmup Rows [default 200]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.kmeans.warmup = 200;
        else config.kmeans.warmup = atoi(input);
        
        printf("Threshold [default 1.5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.kmeans.threshold = 1.5f;
        else config.kmeans.threshold = (float)atof(input);
    } else if (algo_choice == 13) { // Reservoir
        printf("Reservoir Size (k) [default 100]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.reservoir.k = 100;
        else config.reservoir.k = atoi(input);
        
        printf("Threshold [default 1.0]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.reservoir.threshold = 1.0f;
        else config.reservoir.threshold = (float)atof(input);
    } else if (algo_choice == 14) { // CMS
        printf("Width [default 2000]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.cms.width = 2000;
        else config.cms.width = atoi(input);
        
        printf("Depth [default 5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.cms.depth = 5;
        else config.cms.depth = atoi(input);
        
        printf("Threshold [default 0.02]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.cms.threshold = 0.02f;
        else config.cms.threshold = (float)atof(input);
    } else if (algo_choice == 15) { // EWMA
        printf("Alpha [default 0.05]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ewma.alpha = 0.05;
        else config.ewma.alpha = atof(input);
        
        printf("Z-score Threshold (k) [default 1.5]:\n> ");
        if (!is_csv_mode) fgets(input, sizeof(input), stdin);
        if (input[0] == '\n' || input[0] == '\r' || is_csv_mode) config.ewma.k = 1.5;
        else config.ewma.k = atof(input);
    }
    if (!is_csv_mode) {
        printf("\n=====================================\n");
        printf("Loading dataset...\n");
    }
    Dataset ds = load_dataset(ds_path, MAX_FEATURES);
    if (!ds.samples || ds.count == 0) {
        if (!is_csv_mode) printf("Failed to load dataset: %s\n", ds_path);
        return 1;
    }
    if (!is_csv_mode) {
        printf("Done\n");
        printf("Initializing algorithm...\n");
        printf("Done\n");
        printf("Running benchmark...\n");
    }
    
    Metrics metrics = {0};
    BenchmarkResult res = run_benchmark(selected_algo, &config, &ds, &metrics);
    
    if (!is_csv_mode) {
        printf("Done\n");
        printf("Computing metrics...\n");
        printf("Done\n");
        printf("=====================================\n");
    }
    
    const char *algo_name_str = algo_choice == 1 ? "Euclidean" : 
                 algo_choice == 2 ? "Manhattan" :
                 algo_choice == 3 ? "Mahalanobis" :
                 algo_choice == 4 ? "Holt-Winters" :
                 algo_choice == 5 ? "Isolation Forest" :
                 algo_choice == 6 ? "COPOD" :
                 algo_choice == 7 ? "RRCF" :
                 algo_choice == 8 ? "Page-Hinkley" : 
                 algo_choice == 9 ? "Bloom Filter" : 
                 algo_choice == 10 ? "ADWIN" : 
                 algo_choice == 11 ? "CUSUM" : 
                 algo_choice == 12 ? "K-Means" : 
                 algo_choice == 13 ? "Reservoir Sampling" : 
                 algo_choice == 14 ? "Count-Min Sketch" : "EWMA";
                 
    if (is_csv_mode) {
        print_csv_row(ds_choice == 1 ? "Flow" : "TimeSeries", algo_name_str, &res, &metrics);
    } else {
        print_report(algo_name_str, &res, &metrics);
    }
    
    free_dataset(&ds);
    return 0;
}
