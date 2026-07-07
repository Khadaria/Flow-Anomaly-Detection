#ifndef BENCHMARK_H
#define BENCHMARK_H

#include "../config.h"
#include "../algos/algo_interface.h"

/* Global memory allocated tracking for benchmarking */
extern size_t g_allocated_memory;

/* Memory tracking wrappers */
void* track_malloc(size_t size);
void* track_calloc(size_t num, size_t size);
void track_free(void* ptr, size_t size);

/* 
 * run_benchmark()
 *   Executes the benchmark pipeline for a given algorithm and dataset.
 *   Returns the BenchmarkResult and populates the Metrics struct.
 */
BenchmarkResult run_benchmark(const algo_interface_t *algo, 
                              const AlgorithmConfig *config,
                              const Dataset *dataset, 
                              Metrics *out_metrics);

#endif /* BENCHMARK_H */
