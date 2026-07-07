/******************************************************************************
 * File: page_hinkley.h
 *
 * Purpose:
 * Header file for the Page-Hinkley concept drift detection algorithm.
 * Defines configuration structures, state wrappers, and column indices 
 * for analyzing continuous data streams (Flow or Time-Series) to detect 
 * sudden changes in the statistical mean.
 ******************************************************************************/

#ifndef PAGE_HINKLEY_H
#define PAGE_HINKLEY_H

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

/*=========================================================
                Schema Column Mappings
=========================================================*/

/* Flow dataset (CICIDS) */
#define PH_FLOW_COL_TOTAL_FWD_PKTS      2
#define PH_FLOW_COL_TOTAL_BWD_PKTS      3
#define PH_FLOW_COL_FLOW_BYTES_SEC     14
#define PH_FLOW_COL_FLOW_PACKETS_SEC   15
#define PH_FLOW_COL_FLOW_IAT_MEAN      16
#define PH_FLOW_COL_FLOW_IAT_STD       17
#define PH_FLOW_COL_PKT_LEN_MEAN       40
#define PH_FLOW_COL_PKT_LEN_STD        41
#define PH_FLOW_COL_RST_FLAG           45
#define PH_FLOW_COL_PSH_FLAG           47
#define PH_FLOW_COL_ACK_FLAG           48
#define PH_FLOW_COL_DOWN_UP_RATIO      51
#define PH_FLOW_COL_AVG_PKT_SIZE       52
#define PH_FLOW_COL_LABEL              78

/* Time-series dataset */
#define PH_TS_COL_ORIG_IP_BYTES        17
#define PH_TS_COL_ORIG_PKTS           16
#define PH_TS_COL_RESP_PKTS           18
#define PH_TS_COL_LABEL               21

/*=========================================================
                Defaults
=========================================================*/
#define PH_DEFAULT_DEBUG_ROWS          10

/*=========================================================
                Algorithm Configurations
=========================================================*/

/*
 * PageHinkleyParams
 *
 * Parameters for the flow-based Page-Hinkley detector.
 *
 * Members:
 *   min_instances - Burn-in period before checking for drift.
 *   threshold     - The lambda threshold to trigger a drift detection.
 *   alpha         - Decay factor for the running mean.
 *   delta         - Tolerable drift change limit.
 *   debug_rows    - Number of initial rows to print debug output.
 */
typedef struct {
    int    min_instances;
    double threshold;
    double alpha;
    double delta;
    int    debug_rows;
} PageHinkleyParams;

/*
 * PageHinkleySimpleParams
 *
 * Parameters for the time-series Page-Hinkley detector.
 *
 * Members:
 *   min_instances - Burn-in period before checking for drift.
 *   threshold     - The lambda threshold to trigger a drift detection.
 *   delta         - Tolerable drift change limit.
 *   alpha         - Decay factor for the running mean.
 *   attack_window - Number of subsequent samples to flag as anomalous after drift is detected.
 *   debug_rows    - Number of initial rows to print debug output.
 */
typedef struct {
    int    min_instances;
    double threshold;
    double delta;
    double alpha;
    int    attack_window;
    int    debug_rows;
} PageHinkleySimpleParams;

/*=========================================================
                Public API
=========================================================*/

/* Parameter helpers */

PageHinkleyParams ph_get_default_params(void);

int    ph_validate_param(int *value, int min, int max, int default_val);
double ph_validate_double(double *value, double min, double max, double default_val);

PageHinkleyParams ph_get_user_params(void);

PageHinkleySimpleParams ph_simple_get_default_params(void);

int    ph_simple_validate_param(int *value, int min, int max, int default_val);
double ph_simple_validate_double(double *value, double min, double max, double default_val);

PageHinkleySimpleParams ph_simple_get_user_params(void);

/* State init helpers */

void ph_init_state(
    double *mean,
    double *cumulative_sum,
    double *min_cumulative_sum,
    int *drift_detected,
    int *row_count,
    int *drift_points,
    int *recent_drifts,
    int *TP,
    int *TN,
    int *FP,
    int *FN,
    clock_t *start
);

void ph_simple_init_state(
    double *mean,
    double *cumulative_sum,
    double *min_cumulative_sum,
    int *row_count,
    int *drift_points,
    int *remaining_attack_window,
    int *TP,
    int *TN,
    int *FP,
    int *FN,
    clock_t *start
);

/* CSV and feature helpers */

int ph_parse_row(char *line, const char columns[MAX_COLS][MAX_COL_LEN]);

void ph_extract_flow_features(
    const char columns[MAX_COLS][MAX_COL_LEN],
    double *total_fwd_pkts,
    double *total_bwd_pkts,
    double *flow_bytes_sec,
    double *flow_packets_sec,
    double *flow_iat_mean,
    double *flow_iat_std,
    double *packet_len_mean,
    double *packet_len_std,
    double *rst_flag,
    double *psh_flag,
    double *ack_flag,
    double *down_up_ratio,
    double *avg_packet_size
);

int ph_is_valid_features(double flow_bytes_sec, double flow_packets_sec);

void ph_compute_normalizations(
    double flow_bytes_sec,
    double flow_packets_sec,
    double flow_iat_mean,
    double flow_iat_std,
    double packet_len_mean,
    double packet_len_std,
    double avg_packet_size,
    double *n1,
    double *n2,
    double *n3,
    double *n4,
    double *n5,
    double *n6,
    double *n7
);

double ph_compute_flow_balance(double total_fwd, double total_bwd);

double ph_compute_anomaly_score(
    double n1,
    double n2,
    double n3,
    double n4,
    double n5,
    double n6,
    double n7,
    double syn_flag,
    double psh_flag,
    double flow_balance,
    double down_up_ratio
);

/* Time-series helpers */

void ph_simple_extract_ts_features(
    const char columns[MAX_COLS][MAX_COL_LEN],
    double *orig_ip_bytes,
    double *orig_pkts,
    double *resp_pkts
);

double ph_simple_compute_traffic_score(
    double orig_ip_bytes,
    double orig_pkts,
    double resp_pkts
);

/* Label helpers */

int ph_is_attack(const char *label);

int ph_simple_is_attack(const char *label);

/* Drift/state update helpers */

void ph_update_page_hinkley_state(
    double value,
    double *mean,
    double *cumulative_sum,
    double *min_cumulative_sum,
    double alpha,
    double delta
);

void ph_simple_update_state(
    double traffic_score,
    double *mean,
    double *cumulative_sum,
    double *min_cumulative_sum,
    double alpha,
    double delta
);

void ph_check_drift(
    int row_count,
    int min_instances,
    double cumulative_sum,
    double min_cumulative_sum,
    double threshold,
    int *drift_detected,
    int *drift_points,
    double *reset_cumulative_sum,
    double *reset_min_cumulative_sum,
    double *reset_mean
);

int ph_simple_check_drift(
    int row_count,
    int min_instances,
    double cumulative_sum,
    double min_cumulative_sum,
    double threshold,
    int attack_window,
    int *drift_points,
    int *reset_remaining_attack_window,
    double *reset_cumulative_sum,
    double *reset_min_cumulative_sum
);

/* Metrics / debug */

void ph_update_confusion_matrix(
    int actual_attack,
    int predicted_attack,
    int *TP,
    int *TN,
    int *FP,
    int *FN
);

void ph_print_debug_row(
    int row_count,
    double value,
    int actual_attack,
    int predicted_attack,
    int debug_limit
);

void ph_simple_print_debug_row(
    int row_count,
    double traffic_score,
    int actual_attack,
    int predicted_attack,
    int drift_detected,
    int debug_limit
);

void ph_calculate_metrics(
    int TP,
    int TN,
    int FP,
    int FN,
    double *accuracy,
    double *precision,
    double *recall,
    double *f1
);

size_t ph_get_memory_usage_kb(void);

/* Standalone runners */

void run_page_hinkley(void);
void run_page_hinkley_with_params(PageHinkleyParams params);

void run_page_hinkley_simple(void);
void run_page_hinkley_simple_with_params(PageHinkleySimpleParams params);

/*=========================================================
                Framework Plugin Interface
=========================================================*/

/*
 * PageHinkleyCtx
 *
 * State context maintained across iterations.
 */
typedef struct
{
    RunMode mode;

    PageHinkleyParams       flow_params;
    PageHinkleySimpleParams ts_params;

    /* Flow state */
    double mean;
    double cumulative_sum;
    double min_cumulative_sum;

    /* TS state */
    int remaining_attack_window;

    /* Common */
    int row_count;
    int drift_points;
} PageHinkleyCtx;

void *page_hinkley_init(
    const ParamList *params,
    RunMode mode);

AlgoResult page_hinkley_update(
    void *ctx,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count);

size_t page_hinkley_model_bytes(void *ctx);

void page_hinkley_destroy(void *ctx);


#ifdef __cplusplus
}
#endif

#endif /* PAGE_HINKLEY_H */