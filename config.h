/******************************************************************************
 * File: config.h
 *
 * Purpose:
 * Defines the core data structures, schemas, and algorithm configurations
 * used throughout the HPE Flow Anomaly Detection framework. This includes
 * hyperparameters for all supported algorithms and system-wide constants.
 ******************************************************************************/
#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/*=========================================================
                Feature Configuration
=========================================================*/

// Maximum number of numerical features supported by the models.
#define MAX_FEATURES 12

// Maximum length of a line read from a CSV file (in bytes).
#define MAX_LINE 4096

// Alias for MAX_LINE, representing the maximum buffer length for parsing strings.
#define MAX_LINE_LEN 4096

/*=========================================================
                Data Schemas
=========================================================*/

/*
 * Available dataset schemas representing different types of input data.
 */
typedef enum {
    // Unrecognized or uninitialized dataset schema.
    SCHEMA_UNKNOWN = 0,
    
    // Network flow dataset schema (e.g., packet counts, byte counts, duration).
    SCHEMA_FLOW,
    
    // General time-series dataset schema for sequential numerical data.
    SCHEMA_TIMESERIES
} schema_t;

/*=========================================================
                Common Data Structures
=========================================================*/

/*
 * Represents a single observation (row) from a dataset.
 *
 * Members:
 *   x            - Array of numerical feature values.
 *   y_true       - Ground truth label (0 = benign/normal, 1 = anomalous).
 *   ts           - Timestamp in epoch seconds. Used by time-aware algorithms like Holt-Winters.
 *   raw_csv_line - Original CSV line, preserved for algorithms or debuggers needing raw string access.
 */
typedef struct {
    float   x[MAX_FEATURES];
    uint8_t y_true;     /* 0 = benign/normal, 1 = anomalous */
    double  ts;         /* epoch seconds, used by Holt-Winters ordering */
    char    raw_csv_line[1024]; /* Preserved for algorithms requiring raw strings */
} Sample;

/*
 * Represents a complete loaded dataset.
 *
 * Members:
 *   samples      - Pointer to the dynamically allocated array of Sample instances.
 *   count        - Total number of samples in the dataset.
 *   schema       - The schema type of the dataset (e.g., SCHEMA_FLOW).
 *   num_features - The actual number of active features used in this dataset.
 */
typedef struct {
    Sample *samples;
    size_t count;
    schema_t schema;
    size_t num_features;
} Dataset;

/*
 * Represents the output of an algorithm's prediction for a single sample.
 *
 * Members:
 *   y_pred - Predicted label (0 = normal, 1 = anomalous).
 *   score  - Raw anomaly score assigned by the model (higher typically means more anomalous).
 */
typedef struct {
    uint8_t y_pred;     /* 0 = normal, 1 = anomalous */
    float score;        /* raw anomaly score */
} Prediction;

/*
 * Stores evaluation metrics for assessing model performance.
 *
 * Members:
 *   TP, FP, TN, FN        - Confusion matrix counts (True Positives, False Positives, etc.).
 *   precision             - Ratio of correctly predicted anomalies to total predicted anomalies.
 *   recall                - Ratio of correctly predicted anomalies to all actual anomalies (sensitivity).
 *   accuracy              - Overall accuracy of predictions.
 *   specificity           - True negative rate.
 *   f1_score              - Harmonic mean of precision and recall.
 *   false_alarm_rate      - Rate of false positives.
 *   balanced_accuracy     - Arithmetic mean of sensitivity and specificity.
 *   detection_delay_spike - Time/samples taken to detect a sudden spike anomaly.
 *   detection_delay_drift - Time/samples taken to detect a gradual drift anomaly.
 */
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

/*
 * Stores performance and computational benchmarks for an algorithm.
 *
 * Members:
 *   init_time_ms            - Time taken to initialize the model.
 *   train_time_ms           - Time taken to train the model.
 *   predict_time_ms         - Time taken for all predictions.
 *   total_runtime_ms        - Total execution time (init + train + predict).
 *   latency_ns_per_sample   - Average prediction latency per sample in nanoseconds.
 *   cpu_cycles_total        - Total value of the platform performance counter consumed during execution.
 *   cpu_cycles_per_sample   - Average platform performance counter increment per processed sample.
 *   model_memory_bytes      - Memory allocated for the model state.
 *   peak_heap_bytes         - Peak heap memory usage during execution.
 *   rows_processed          - Number of dataset rows successfully processed.
 *   throughput_rows_per_sec - Processed rows per second.
 *   best_threshold          - Best empirical threshold found during optimization (if any).
 */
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

/*=========================================================
                Algorithm Configurations
=========================================================*/

/*
 * Configuration for Euclidean Distance detector.
 *
 * Hyperparameters:
 *   threshold - Distance limit above which a sample is flagged as anomalous.
 *               Increasing it lowers false positives but increases false negatives.
 *               Typical range: 0.0 - 100.0. Default: 2.0.
 */
typedef struct {
    float threshold;
} EuclidConfig;

/*
 * Configuration for Manhattan Distance detector.
 *
 * Hyperparameters:
 *   threshold - Distance limit for anomaly classification based on L1 norm.
 *               Increasing it reduces sensitivity, lowering false positives.
 *               Typical range: 0.0 - 100.0. Default: 5.0.
 */
typedef struct {
    float threshold;
} ManhattanConfig;

/*
 * Configuration for Mahalanobis Distance detector.
 *
 * Hyperparameters:
 *   threshold - Mahalanobis distance cutoff for anomalies.
 *               Controls sensitivity to outliers considering dataset covariance.
 *               Typical range: 1.0 - 10.0. Default: 3.0.
 *   eps       - Small constant added to the covariance diagonal to prevent
 *               singular matrix inversion errors.
 *               Typical range: 1e-6 - 1e-3. Default: 1e-6.
 */
typedef struct {
    float threshold;
    float eps;
} MahalanobisConfig;

/*
 * Supported signal streams for the Holt-Winters algorithm.
 */
typedef enum {
    HW_SIGNAL_BYTE_RATE = 0, // Track byte rate variations
    HW_SIGNAL_PKT_RATE  = 1, // Track packet rate variations
    HW_SIGNAL_NONE = -1      // Uninitialized or disabled
} hw_signal_t;

/*
 * Configuration for the Holt-Winters Exponential Smoothing model.
 *
 * Hyperparameters:
 *   threshold         - Deviation limit from the predicted value for anomalies.
 *                       Increasing this makes the model less sensitive to variance.
 *   alpha             - Data smoothing factor. Higher alpha heavily weights recent observations.
 *                       Range: 0.0 - 1.0. Default: 0.3.
 *   beta              - Trend smoothing factor. Higher beta reacts faster to trend changes.
 *                       Range: 0.0 - 1.0. Default: 0.1.
 *   gamma             - Seasonal smoothing factor. Higher gamma adapts quickly to seasonality shifts.
 *                       Range: 0.0 - 1.0. Default: 0.1.
 *   current_hw_signal - The specific signal index the algorithm should monitor.
 */
typedef struct {
    float threshold;
    float alpha;
    float beta;
    float gamma;
    hw_signal_t current_hw_signal;
} HoltWintersConfig;

/*
 * Configuration for Isolation Forest.
 *
 * Hyperparameters:
 *   threshold      - Score threshold for classification. Isolation forest scores
 *                    are typically normalized.
 *                    Typical range: 0.5 - 0.8. Default: 0.6.
 *   num_trees      - Number of internal isolation trees to construct.
 *                    Increasing it improves stability and precision but costs memory and CPU.
 *                    Typical range: 50 - 200. Default: 100.
 *   subsample_size - Number of samples used to build each tree.
 *                    Decreasing it prevents masking of anomalies but reduces accuracy.
 *                    Typical range: 128 - 512. Default: 256.
 */
typedef struct {
    float threshold;
    size_t num_trees;
    size_t subsample_size;
} IForestConfig;

/*
 * Configuration for Page-Hinkley Change Detection.
 *
 * Hyperparameters:
 *   threshold - Minimum accumulated difference (drift) to trigger a change detection.
 *               Increasing it delays detection (higher false negatives) but is robust to noise.
 *               Typical range: 10.0 - 100.0. Default: 50.0.
 */
typedef struct {
    int min_instances;
    float threshold;
    float alpha;
    float delta;
    int debug_rows;
} PageHinkleyConfig;

/*
 * Configuration for ADWIN (Adaptive Windowing) Concept Drift Detector.
 *
 * Hyperparameters:
 *   delta - Confidence limit. Defines the statistical strictness of the drift test.
 *           Increasing it makes the algorithm more sensitive to changes (higher false positives).
 *           Decreasing it makes it more conservative.
 *           Typical range: 0.001 - 0.1. Default: 0.01.
 */
typedef struct {
    double delta;
    float threshold;
} AdwinConfig;

/*
 * Configuration for CUSUM (Cumulative Sum) Change Detection.
 *
 * Hyperparameters:
 *   threshold - The limit the cumulative sum must exceed to trigger an anomaly.
 *               Increasing it reduces false alarms but delays true detections.
 *               Typical range: 2.0 - 10.0. Default: 5.0.
 *   drift     - The expected allowable deviation (slack) from the mean.
 *               Prevents small natural fluctuations from accumulating into false alarms.
 *               Typical range: 0.1 - 1.0. Default: 0.5.
 */
typedef struct {
    double threshold;
    double drift;
} CusumConfig;

/*
 * Configuration for K-Means Clustering.
 *
 * Hyperparameters:
 *   k      - Number of clusters to group the data into.
 *            Increasing it overfits the data, decreasing it may group anomalies with normal data.
 *            Typical range: 2 - 20. Default: 5.
 *   warmup - Number of initial samples to process for determining initial centroids
 *            before classifying new points.
 *            Typical range: 100 - 1000. Default: 500.
 */
typedef struct {
    int k;
    int warmup;
    float threshold;
} KMeansConfig;

/*
 * Configuration for Reservoir Sampling.
 *
 * Hyperparameters:
 *   k - Maximum size of the reservoir (number of samples kept in memory).
 *       Increasing it provides a better statistical representation at the cost of memory.
 *       Typical range: 100 - 10000. Default: 1000.
 */
typedef struct {
    int k;
    float threshold;
} ReservoirConfig;

/*
 * Configuration for Count-Min Sketch (CMS) frequency estimation.
 *
 * Hyperparameters:
 *   width       - Number of columns in the hash matrix. Determines the error bound.
 *                 Increasing it reduces hash collisions and improves precision.
 *   depth       - Number of rows (independent hash functions). Determines certainty.
 *                 Increasing it reduces the probability of a large error.
 *   threshold   - Frequency threshold relative to the window size to flag anomalies.
 *   window_size - The number of recent elements evaluated to determine the heavy hitter frequency.
 */
typedef struct {
    int width;
    int depth;
    float threshold;
    int window_size;
} CmsConfig;

/*
 * Configuration for Exponentially Weighted Moving Average (EWMA).
 *
 * Hyperparameters:
 *   alpha - The weighting factor applied to the most recent observation.
 *           Increasing it (closer to 1) makes the model react faster to recent changes.
 *           Decreasing it smooths out noise but delays detection.
 *           Typical range: 0.05 - 0.3. Default: 0.1.
 *   k     - Standard deviation multiplier for the threshold.
 *           Increasing it makes the model less sensitive (fewer false positives).
 *           Typical range: 2.0 - 4.0. Default: 3.0.
 */
typedef struct {
    float alpha;
    float k;
} EwmaConfig;

/*
 * Configuration for COPOD.
 */
typedef struct {
    int max_rows;
    int percentile;
    int debug_rows;
} CopodConfig;

/*
 * Configuration for RRCF.
 */
typedef struct {
    int num_trees;
    double threshold_high;
    double threshold_low;
    int anomaly_window;
    double threshold; // Used for TS mode
    int debug_rows;
} RrcfConfig;

/*
 * Union encapsulating all algorithm-specific configurations.
 * Allows passing a unified config struct to any algorithm via the interface.
 */
typedef union {
    EuclidConfig euclid;
    ManhattanConfig manhattan;
    MahalanobisConfig mahalanobis;
    HoltWintersConfig holt_winters;
    IForestConfig iforest;
    CopodConfig copod;
    RrcfConfig rrcf;
    PageHinkleyConfig ph;
    AdwinConfig adwin;
    CusumConfig cusum;
    KMeansConfig kmeans;
    ReservoirConfig reservoir;
    CmsConfig cms;
    EwmaConfig ewma;
} AlgorithmConfig;

#endif /* CONFIG_H */
