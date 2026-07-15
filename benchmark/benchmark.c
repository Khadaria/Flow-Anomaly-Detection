/******************************************************************************
 * File: benchmark.c
 *
 * Purpose:
 * Implements resource tracking and the core benchmarking pipeline.
 * Simulates a realistic data flow by executing training and prediction
 * phases separately, capturing timing, CPU cycles, and heap memory
 * usage. Also contains automatic threshold tuning logic.
 ******************************************************************************/
#include "benchmark.h"
#include "../utils/timer.h"
#include "../metrics/metrics.h"
#include <stdio.h>
#include <stdlib.h>

/*=========================================================
                Memory Tracking
=========================================================*/

size_t g_allocated_memory = 0;
size_t g_peak_memory = 0;

/*
 * update_peak_memory()
 *
 * Records a new high mark whenever the currently tracked allocation
 * exceeds the previous peak.
 */
static void update_peak_memory(void)
{
    if (g_allocated_memory > g_peak_memory) {
        g_peak_memory = g_allocated_memory;
    }
}

/*
 * track_malloc()
 *
 * Wraps malloc() to track total allocated heap memory.
 * Caller owns the returned pointer and must free it via track_free().
 *
 * Parameters:
 *   size - Number of bytes to allocate.
 *
 * Return:
 *   Pointer to the allocated memory, or NULL if allocation fails.
 */
void* track_malloc(size_t size) {
    void* ptr = malloc(size);
    if (ptr) {
        g_allocated_memory += size;
        update_peak_memory();
    }
    return ptr;
}

/*
 * track_calloc()
 *
 * Wraps calloc() to track total allocated heap memory and zero-initialize it.
 * Caller owns the returned pointer and must free it via track_free().
 *
 * Parameters:
 *   num  - Number of elements.
 *   size - Size of each element in bytes.
 *
 * Return:
 *   Pointer to the zero-initialized allocated memory, or NULL if it fails.
 */
void* track_calloc(size_t num, size_t size) {
    void* ptr = calloc(num, size);
    if (ptr) {
        g_allocated_memory += (num * size);
        update_peak_memory();
    }
    return ptr;
}

/*
 * track_free()
 *
 * Wraps free() to safely decrement the total allocated memory counter.
 *
 * Parameters:
 *   ptr  - Pointer to the memory block to free.
 *   size - Original size of the memory block in bytes.
 *
 * Return:
 *   None
 */
void track_free(void* ptr, size_t size) {
    if (ptr) {
        if (g_allocated_memory >= size) {
            g_allocated_memory -= size;
        } else {
            g_allocated_memory = 0;
        }
        free(ptr);
    }
}

/*=========================================================
                Algorithm Benchmarking
=========================================================*/

/*
 * tune_threshold()
 *
 * Explores a linear space of possible threshold values to find the one
 * that maximizes the F1-score for the test set. Useful for algorithms
 * that output raw scores instead of normalized probabilities.
 *
 * Parameters:
 *   preds   - Array of initial Prediction objects.
 *   samples - Array of test Sample objects (ground truth).
 *   count   - Number of elements in the arrays.
 *
 * Return:
 *   The threshold value that achieves the best F1-score.
 */
static float tune_threshold(const Prediction *preds, const Sample *samples, size_t count) {
    if (count == 0) return 0.0f;
    float min_score = preds[0].score;
    float max_score = preds[0].score;
    for (size_t i = 1; i < count; i++) {
        if (preds[i].score < min_score) min_score = preds[i].score;
        if (preds[i].score > max_score) max_score = preds[i].score;
    }
    
    float best_thresh = min_score;
    float best_f1 = -1.0f;
    
    int steps = 1000;
    float step_size = (max_score - min_score) / steps;
    if (step_size == 0) return min_score;
    
    for (int i = 0; i <= steps; i++) {
        float thresh = min_score + i * step_size;
        
        size_t tp = 0, fp = 0, fn = 0;
        for (size_t j = 0; j < count; j++) {
            int pred = (preds[j].score > thresh) ? 1 : 0;
            if (pred == 1 && samples[j].y_true == 1) tp++;
            if (pred == 1 && samples[j].y_true == 0) fp++;
            if (pred == 0 && samples[j].y_true == 1) fn++;
        }
        
        float precision = (tp + fp > 0) ? (float)tp / (tp + fp) : 0.0f;
        float recall = (tp + fn > 0) ? (float)tp / (tp + fn) : 0.0f;
        float f1 = (precision + recall > 0) ? 2.0f * (precision * recall) / (precision + recall) : 0.0f;
        
        if (f1 > best_f1) {
            best_f1 = f1;
            best_thresh = thresh;
        }
    }
    return best_thresh;
}

/*
 * run_benchmark()
 *
 * Algorithm Flow:
 *   1. Split the provided dataset into 80% training and 20% testing subsets.
 *   2. Invoke `algo->init()` to instantiate the model and measure memory overhead.
 *   3. Invoke `algo->train()` on the training subset, measuring execution time.
 *   4. Invoke `algo->predict()` on each sample in the test subset sequentially,
 *      measuring CPU cycle consumption and latency per sample.
 *   5. Clean up model memory via `algo->cleanup()`.
 *   6. Auto-tune the decision threshold on the test set predictions to maximize
 *      F1-score. If tuning yields a better F1-score, update predictions.
 *   7. Calculate and populate final execution metrics and statistical metrics.
 *
 * Parameters:
 *   algo        - Pointer to the algorithm interface to execute.
 *   config      - Hyperparameter configuration union.
 *   dataset     - Full dataset to evaluate against.
 *   out_metrics - Pointer to the Metrics struct to populate.
 *
 * Return:
 *   BenchmarkResult containing resource, timing, and latency benchmarks.
 */
BenchmarkResult run_benchmark(const algo_interface_t *algo, 
                              const AlgorithmConfig *config,
                              const Dataset *dataset, 
                              Metrics *out_metrics) {
    BenchmarkResult res = {0};
    if (!algo || !dataset || !out_metrics) return res;
    
    // Split 80/20 train/test
    size_t n_train = (size_t)(dataset->count * 0.8);
    size_t n_test = dataset->count - n_train;
    
    if (n_train == 0 || n_test == 0) return res;
    
    Sample *train_set = dataset->samples;
    Sample *test_set = dataset->samples + n_train;
    
    double t_start = get_time_ms();
    
    // Init
    double t0 = get_time_ms();
    size_t mem_before = g_allocated_memory;
    g_peak_memory = g_allocated_memory;

    void *model = algo->init(config, dataset->schema);

    update_peak_memory();
    res.init_time_ms = get_time_ms() - t0;
    
    // Train
    t0 = get_time_ms();
    algo->train(model, train_set, n_train);
    update_peak_memory();
    res.train_time_ms = get_time_ms() - t0;
    
    res.model_memory_bytes = g_allocated_memory - mem_before;

    
    // Predict
    Prediction *preds = (Prediction*)malloc(n_test * sizeof(Prediction));
    t0 = get_time_ms();
    uint64_t c0 = get_cpu_cycles();
    
    for (size_t i = 0; i < n_test; i++) {
        preds[i] = algo->predict(model, &test_set[i]);
    }
    
    uint64_t c1 = get_cpu_cycles();
    res.predict_time_ms = get_time_ms() - t0;
    
    res.cpu_cycles_total = (c1 - c0);
    res.cpu_cycles_per_sample = res.cpu_cycles_total / n_test;
    res.latency_ns_per_sample = (res.predict_time_ms * 1000000.0) / n_test;
    update_peak_memory();
    res.peak_heap_bytes = g_peak_memory;
    // Cleanup
    algo->cleanup(model);
    
    res.total_runtime_ms = get_time_ms() - t_start;
    res.rows_processed = n_test;
    res.throughput_rows_per_sec = (n_test / res.predict_time_ms) * 1000.0;
    
    // Auto-Tune Threshold to maximize F1 on the test set
    /* DISABLED by user request
    Metrics native_m = compute_metrics(preds, test_set, n_test);
    float best_thresh = tune_threshold(preds, test_set, n_test);
    
    // Check if tuning actually helps
    size_t tp = 0, fp = 0, fn = 0;
    for (size_t j = 0; j < n_test; j++) {
        int pred = (preds[j].score > best_thresh) ? 1 : 0;
        if (pred == 1 && test_set[j].y_true == 1) tp++;
        if (pred == 1 && test_set[j].y_true == 0) fp++;
        if (pred == 0 && test_set[j].y_true == 1) fn++;
    }
    float precision = (tp + fp > 0) ? (float)tp / (tp + fp) : 0.0f;
    float recall = (tp + fn > 0) ? (float)tp / (tp + fn) : 0.0f;
    float tuned_f1 = (precision + recall > 0) ? 2.0f * (precision * recall) / (precision + recall) : 0.0f;
    
    if (tuned_f1 > native_m.f1_score) {
        res.best_threshold = best_thresh;
        for (size_t i = 0; i < n_test; i++) {
            preds[i].y_pred = (preds[i].score > best_thresh) ? 1 : 0;
        }
    } else {
        res.best_threshold = 0.0f; // native threshold used
    }
    */
    res.best_threshold = 0.0f; // autotuner disabled, use native prediction
    
    // Metrics
    *out_metrics = compute_metrics(preds, test_set, n_test);
    free(preds);
    
    return res;
}
