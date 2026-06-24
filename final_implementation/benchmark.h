/*
 * File: benchmark.h
 * Purpose: Framework for capturing execution performance.
 * Description: High-resolution timing and benchmarking structures.
 * Dependencies: <stdint.h>
 */

#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <stdint.h>

/*
 * benchmark_stats_t
 *
 * Structure holding benchmark statistics.
 */
typedef struct
{
    char algo_name[64];
    uint64_t execution_time_us;
    uint32_t rows_processed;
    uint32_t cycles_per_update;
    uint32_t peak_memory;
    uint32_t model_size;
    uint32_t anomaly_count;
} benchmark_stats_t;

/*
 * benchmark_init()
 *
 * Initializes the benchmark subsystem.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void benchmark_init(void);

/*
 * benchmark_add()
 *
 * Adds benchmark statistics for an algorithm.
 *
 * Parameters:
 *    stats - pointer to the populated statistics
 *
 * Return:
 *    1 on success, 0 on failure
 */
int benchmark_add(const benchmark_stats_t* stats);

/*
 * benchmark_save_csv()
 *
 * Exports the benchmark data to a CSV file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int benchmark_save_csv(const char* filepath);

/*
 * benchmark_save_json()
 *
 * Exports the benchmark data to a JSON file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int benchmark_save_json(const char* filepath);

/*
 * benchmark_get_time_us()
 *
 * Retrieves the current monotonic time in microseconds.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    uint64_t current time in microseconds
 */
uint64_t benchmark_get_time_us(void);

#endif /* BENCHMARK_H */
