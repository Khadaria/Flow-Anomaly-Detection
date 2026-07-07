#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* --- Feature Configuration --- */
#define MAX_FEATURES 12
#define MAX_LINE 4096
#define MAX_LINE_LEN 4096

/* --- Data Schemas --- */
typedef enum {
    SCHEMA_UNKNOWN = 0,
    SCHEMA_FLOW,
    SCHEMA_TIMESERIES
} schema_t;

/* --- Common Data Structures --- */

typedef struct {
    float   x[MAX_FEATURES];
    uint8_t y_true;     /* 0 = benign/normal, 1 = anomalous */
    double  ts;         /* epoch seconds, used by Holt-Winters ordering */
    char    raw_csv_line[1024]; /* Preserved for algorithms requiring raw strings */
} Sample;

typedef struct {
    Sample *samples;
    size_t count;
    schema_t schema;
    size_t num_features;
} Dataset;

typedef struct {
    uint8_t y_pred;     /* 0 = normal, 1 = anomalous */
    float score;        /* raw anomaly score */
} Prediction;

typedef struct {
    size_t TP, FP, TN, FN;
    double precision;
    double recall;
    double accuracy;
    double specificity;
    double f1_score;
    double false_alarm_rate;
    double balanced_accuracy;
    size_t detection_delay_spike;
    size_t detection_delay_drift;
} Metrics;

typedef struct {
    double init_time_ms;
    double train_time_ms;
    double predict_time_ms;
    double total_runtime_ms;
    double latency_ns_per_sample;
    long long cpu_cycles_total;
    long long cpu_cycles_per_sample;
    size_t model_memory_bytes;
    size_t peak_heap_bytes;
    size_t rows_processed;
    double throughput_rows_per_sec;
    float best_threshold;
} BenchmarkResult;

/* --- Algorithm Configurations --- */

typedef struct {
    float threshold;
} EuclidConfig;

typedef struct {
    float threshold;
} ManhattanConfig;

typedef struct {
    float threshold;
    float eps;
} MahalanobisConfig;

typedef enum {
    HW_SIGNAL_BYTE_RATE = 0,
    HW_SIGNAL_PKT_RATE  = 1,
    HW_SIGNAL_NONE = -1
} hw_signal_t;

typedef struct {
    float threshold;
    float alpha;
    float beta;
    float gamma;
    hw_signal_t current_hw_signal;
} HoltWintersConfig;

typedef struct {
    float threshold;
    size_t num_trees;
    size_t subsample_size;
} IForestConfig;

typedef struct {
    float threshold;
} PageHinkleyConfig;

typedef struct {
    double delta;
} AdwinConfig;

typedef struct {
    double threshold;
    double drift;
} CusumConfig;

typedef struct {
    int k;
    int warmup;
} KMeansConfig;

typedef struct {
    int k;
} ReservoirConfig;

typedef struct {
    int width;
    int depth;
    float threshold;
    int window_size;
} CmsConfig;

typedef struct {
    float alpha;
    float k;
} EwmaConfig;

typedef union {
    EuclidConfig euclid;
    ManhattanConfig manhattan;
    MahalanobisConfig mahalanobis;
    HoltWintersConfig holt_winters;
    IForestConfig iforest;
    PageHinkleyConfig ph;
    AdwinConfig adwin;
    CusumConfig cusum;
    KMeansConfig kmeans;
    ReservoirConfig reservoir;
    CmsConfig cms;
    EwmaConfig ewma;
} AlgorithmConfig;

#endif /* CONFIG_H */
