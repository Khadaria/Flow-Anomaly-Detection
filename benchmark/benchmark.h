/******************************************************************************
 * File: benchmark.h
 *
 * Purpose:
 * Exposes benchmarking and resource tracking utilities used to evaluate
 * anomaly detection algorithms. Includes memory allocators with tracking
 * overhead and the core benchmarking pipeline executor.
 ******************************************************************************/
#ifndef BENCHMARK_H
#define BENCHMARK_H

#include "../config.h"
#include "../algos/algo_interface.h"

/*=========================================================
                Memory Tracking Utilities
=========================================================*/

/* Global memory allocated tracking for benchmarking.
 * This counter is updated by the track_ wrappers. */
extern size_t g_peak_memory;
extern size_t g_allocated_memory;

/* Memory tracking wrappers.
 * Caller owns the returned pointers and must free them via track_free(). */
void* track_malloc(size_t size);
void* track_calloc(size_t num, size_t size);
void track_free(void* ptr, size_t size);

/*=========================================================
                Benchmark Pipeline
=========================================================*/

/* 
 * run_benchmark()
 *
 * Executes the benchmark pipeline for a given algorithm and dataset.
 * Splits the dataset 80/20 for train/test, invokes init/train/predict
 * lifecycle functions, and calculates all computational overhead metrics.
 * 
 * Parameters:
 *   algo        - Pointer to the algorithm interface to execute.
 *   config      - Hyperparameter configuration union.
 *   dataset     - Full dataset to evaluate against.
 *   out_metrics - Output parameter for classification metrics (precision, recall, etc.).
 *
 * Return:
 *   BenchmarkResult structure containing CPU, latency, and throughput metrics.
 */
BenchmarkResult run_benchmark(const algo_interface_t *algo, 
                              const AlgorithmConfig *config,
                              const Dataset *dataset, 
                              Metrics *out_metrics);

#endif /* BENCHMARK_H */
