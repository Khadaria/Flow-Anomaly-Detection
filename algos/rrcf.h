/******************************************************************************
 * File: rrcf.h
 *
 * Purpose:
 * Header file for the Robust Random Cut Forest (RRCF) anomaly detection algorithm.
 * Defines the public interface, parameter structures, schema mappings, and 
 * context wrappers for maintaining an ensemble of randomized trees across 
 * continuous data streams (Flow or Time-Series).
 ******************************************************************************/

#ifndef RRCF_H
#define RRCF_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#ifndef MAX_COLS
#define MAX_COLS 128
#define MAX_COL_LEN 256
#endif

#ifndef RUN_MODE_DEFINED
#define RUN_MODE_DEFINED
typedef int RunMode;
#define MODE_FLOW 0
#define MODE_TS 1
#endif

#ifndef ALGO_OPS_DEFINED
#define ALGO_OPS_DEFINED
typedef struct {
    int prediction;
    int actual;
    float anomaly_score;
} AlgoResult;
typedef void ParamList; /* dummy */
float param_get(const ParamList *p, const char *key, float def);
#endif

#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/*=========================================================
                Schema Column Mappings
=========================================================*/

/* Flow dataset columns */
#define RRCF_FLOW_COL_FLOW_DURATION    1
#define RRCF_FLOW_COL_TOTAL_FWD_PKTS   2
#define RRCF_FLOW_COL_TOTAL_BWD_PKTS   3
#define RRCF_FLOW_COL_FLOW_BYTES_SEC  14
#define RRCF_FLOW_COL_FLOW_PACKETS_SEC 15
#define RRCF_FLOW_COL_FLOW_IAT_MEAN   16
#define RRCF_FLOW_COL_FLOW_IAT_STD    17
#define RRCF_FLOW_COL_PKT_LEN_STD     41
#define RRCF_FLOW_COL_RST_FLAG        45
#define RRCF_FLOW_COL_ACK_FLAG        48
#define RRCF_FLOW_COL_AVG_PKT_SIZE    52
#define RRCF_FLOW_COL_LABEL           78

/* Time-series dataset columns */
#define RRCF_TS_COL_DURATION           8
#define RRCF_TS_COL_ORIG_BYTES         9
#define RRCF_TS_COL_RESP_BYTES        10
#define RRCF_TS_COL_ORIG_PKTS         16
#define RRCF_TS_COL_RESP_PKTS         18
#define RRCF_TS_COL_LABEL             21

/*=========================================================
                Algorithm Configurations
=========================================================*/

/*
 * RRCFParams
 *
 * Configuration parameters for the Flow dataset.
 *
 * Members:
 *   num_trees      - The number of random cut trees in the ensemble.
 *   threshold_high - High anomaly score threshold (strong anomaly signal).
 *   threshold_low  - Low anomaly score threshold (weak anomaly signal).
 *   anomaly_window - Number of recent anomalies needed to trigger a detection.
 *   debug_rows     - Number of initial rows to print debug output.
 */
typedef struct {
    int    num_trees;
    double threshold_high;
    double threshold_low;
    int    anomaly_window;
    int    debug_rows;
} RRCFParams;

/*
 * RRCFAltParams
 *
 * Configuration parameters for the Time-Series dataset.
 *
 * Members:
 *   num_trees  - The number of random cut trees in the ensemble.
 *   threshold  - Anomaly score threshold.
 *   debug_rows - Number of initial rows to print debug output.
 */
typedef struct {
    int    num_trees;
    double threshold;
    int    debug_rows;
} RRCFAltParams;

/*=========================================================
                Result and Row State
=========================================================*/

/*
 * RRCFResult
 *
 * Tracks evaluation metrics and profiling info.
 */
typedef struct {
    int    rows_processed;
    int    anomalies;
    int    TP, TN, FP, FN;
    double accuracy;
    double precision;
    double recall;
    double f1;
    double cpu_time;
    size_t memory_kb;
} RRCFResult;

/*
 * RRCFTimeSeriesRow
 *
 * Parsed feature state for a single Time-Series row.
 */
typedef struct {
    double duration;
    double orig_bytes;
    double resp_bytes;
    double orig_pkts;
    double resp_pkts;
    double imbalance;
    char   label[64];
    int    actual_attack;
    int    predicted_attack;
    double anomaly_score;
} RRCFTimeSeriesRow;

/*=========================================================
                Framework Plugin Interface
=========================================================*/

/*
 * RRCFCtx
 *
 * State context maintained across iterations.
 */
typedef struct {
    RunMode      mode;
    RRCFParams   flow_params;
    RRCFAltParams ts_params;
    int          row_count;
    int          recent_anomalies;
    double       last_score;
} RRCFCtx;

/* Params */
RRCFParams    rrcf_get_default_params(void);
RRCFAltParams rrcf_alt_get_default_params(void);
int           rrcf_validate_param(int *value, int min, int max, int default_val);
double        rrcf_validate_double(double *value, double min, double max, double default_val);
RRCFParams    rrcf_get_user_params(void);
RRCFAltParams rrcf_alt_get_user_params(void);

/* CSV / random / labels */
int    rrcf_parse_columns(char *line,
                          char columns[MAX_COLS][MAX_COL_LEN],
                          int max_cols);
double rrcf_random_double(double min, double max);
double rrcf_alt_random_double(double min, double max);
double rrcf_normalize(double value, double max_val);
int    rrcf_is_attack_label(const char *label);

/* Scoring */
double rrcf_compute_score(const char columns[MAX_COLS][MAX_COL_LEN],
                          int column,
                          int num_trees);

/* Confusion / metrics / debug */
void   rrcf_update_confusion_matrix(int actual_attack, int predicted_attack,
                                    int *TP, int *TN, int *FP, int *FN);
void   rrcf_print_debug_row(int row_count, double score,
                            int actual_attack, int predicted_attack,
                            int debug_limit);
void   rrcf_calculate_metrics(int TP, int TN, int FP, int FN,
                              double *accuracy, double *precision,
                              double *recall, double *f1);
size_t rrcf_get_memory_usage_kb(void);

/* Alternate TS */
RRCFTimeSeriesRow rrcf_alt_get_default_row(void);
void   rrcf_alt_compute_features(RRCFTimeSeriesRow *row,
                                 const char columns[MAX_COLS][MAX_COL_LEN],
                                 int column_count);
double rrcf_alt_compute_anomaly_score(const RRCFTimeSeriesRow *row,
                                      int num_trees);
int    rrcf_alt_predict_attack(double anomaly_score, double threshold);
void   rrcf_alt_update_confusion_matrix(int actual_attack, int predicted_attack,
                                        int *TP, int *TN, int *FP, int *FN);
void   rrcf_alt_print_row_debug(int row_count,
                                const RRCFTimeSeriesRow *row,
                                int debug_limit);
void   rrcf_alt_print_final_results(int row_count, int anomaly_count,
                                    int TP, int TN, int FP, int FN,
                                    clock_t start, clock_t end);

/* CLI runners */
void run_rrcf(void);
void run_rrcf_with_params(RRCFParams params);
void run_rrcf_alt(void);
void run_rrcf_alt_with_params(RRCFAltParams params);

#ifdef __cplusplus
}
#endif

#endif /* RRCF_H */