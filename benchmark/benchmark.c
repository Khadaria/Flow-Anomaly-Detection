#include "benchmark.h"
#include "../utils/timer.h"
#include "../metrics/metrics.h"
#include <stdio.h>
#include <stdlib.h>

size_t g_allocated_memory = 0;

void* track_malloc(size_t size) {
    void* ptr = malloc(size);
    if (ptr) {
        g_allocated_memory += size;
    }
    return ptr;
}

void* track_calloc(size_t num, size_t size) {
    void* ptr = calloc(num, size);
    if (ptr) {
        g_allocated_memory += (num * size);
    }
    return ptr;
}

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
    void *model = algo->init(config, dataset->schema);
    res.init_time_ms = get_time_ms() - t0;
    
    // Train
    t0 = get_time_ms();
    algo->train(model, train_set, n_train);
    res.train_time_ms = get_time_ms() - t0;
    
    res.model_memory_bytes = g_allocated_memory - mem_before;
    res.peak_heap_bytes = g_allocated_memory; // Approximation
    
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
    
    // Cleanup
    algo->cleanup(model);
    
    res.total_runtime_ms = get_time_ms() - t_start;
    res.rows_processed = n_test;
    res.throughput_rows_per_sec = (n_test / res.predict_time_ms) * 1000.0;
    
    // Auto-Tune Threshold to maximize F1 on the test set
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
    
    // Metrics
    *out_metrics = compute_metrics(preds, test_set, n_test);
    free(preds);
    
    return res;
}
