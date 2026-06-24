/*
 * File: benchmark.c
 * Purpose: Implementation of benchmarking framework.
 * Description: Captures timing and writes benchmark data to disk.
 * Dependencies: benchmark.h, <stdio.h>, <string.h>, <time.h>
 */

#include "benchmark.h"
#include "common.h"
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

static benchmark_stats_t g_bench_db[MAX_ALGOS];
static uint32_t g_bench_count = 0;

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
uint64_t benchmark_get_time_us(void)
{
#if defined(_WIN32)
    LARGE_INTEGER freq;
    LARGE_INTEGER time;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&time);
    return (uint64_t)((time.QuadPart * 1000000ULL) / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)(ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL);
#endif
}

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
void benchmark_init(void)
{
    g_bench_count = 0;
    for (uint32_t i = 0; i < MAX_ALGOS; i++)
    {
        memset(&g_bench_db[i], 0, sizeof(benchmark_stats_t));
    }
}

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
int benchmark_add(const benchmark_stats_t* stats)
{
    if (!stats) return 0;

    for (uint32_t i = 0; i < g_bench_count; i++)
    {
        if (strcmp(g_bench_db[i].algo_name, stats->algo_name) == 0)
        {
            g_bench_db[i] = *stats;
            return 1;
        }
    }

    if (g_bench_count < MAX_ALGOS)
    {
        g_bench_db[g_bench_count] = *stats;
        g_bench_count++;
        return 1;
    }
    return 0;
}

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
int benchmark_save_csv(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "Algorithm,Execution_Time_us,Rows_Processed,Cycles_Per_Update,Peak_Memory,Model_Size,Anomaly_Count\n");
    for (uint32_t i = 0; i < g_bench_count; i++)
    {
        fprintf(f, "%s,%llu,%u,%u,%u,%u,%u\n",
                g_bench_db[i].algo_name,
                (unsigned long long)g_bench_db[i].execution_time_us,
                g_bench_db[i].rows_processed,
                g_bench_db[i].cycles_per_update,
                g_bench_db[i].peak_memory,
                g_bench_db[i].model_size,
                g_bench_db[i].anomaly_count);
    }

    fclose(f);
    return 1;
}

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
int benchmark_save_json(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "[\n");
    for (uint32_t i = 0; i < g_bench_count; i++)
    {
        fprintf(f, "  {\n");
        fprintf(f, "    \"algo_name\": \"%s\",\n", g_bench_db[i].algo_name);
        fprintf(f, "    \"execution_time_us\": %llu,\n", (unsigned long long)g_bench_db[i].execution_time_us);
        fprintf(f, "    \"rows_processed\": %u,\n", g_bench_db[i].rows_processed);
        fprintf(f, "    \"cycles_per_update\": %u,\n", g_bench_db[i].cycles_per_update);
        fprintf(f, "    \"peak_memory\": %u,\n", g_bench_db[i].peak_memory);
        fprintf(f, "    \"model_size\": %u,\n", g_bench_db[i].model_size);
        fprintf(f, "    \"anomaly_count\": %u\n", g_bench_db[i].anomaly_count);
        fprintf(f, "  }%s\n", (i == g_bench_count - 1) ? "" : ",");
    }
    fprintf(f, "]\n");

    fclose(f);
    return 1;
}
