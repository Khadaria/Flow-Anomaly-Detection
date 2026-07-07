/*
 * rrcf.c
 *
 * Author: Vanshika Vishnawat
 * Description:
 *   Framework-compatible Robust Random Cut Forest (RRCF) implementation for
 *   both the CICIDS flow dataset and the time-series dataset. Includes
 *   standalone runners and a plugin interface for the shared framework.
 */

#include "rrcf.h"
#include "rrcf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <windows.h>
#include <psapi.h>

/* ================================================================
 * Internal helpers
 * ================================================================ */




 int rrcf_parse_columns(char *line, char columns[MAX_COLS][MAX_COL_LEN], int max_cols)
{
    char *token = strtok(line, ",");
    int column = 0;

    while (token && column < max_cols) {
        strncpy(columns[column], token, MAX_COL_LEN - 1);
        columns[column][MAX_COL_LEN - 1] = '\0';
        token = strtok(NULL, ",");
        column++;
    }
    return column;
}

/* ================================================================
 * Parameter helpers
 * ================================================================ */

RRCFParams rrcf_get_default_params(void)
{
    RRCFParams params = {
        .num_trees      = 10,
        .threshold_high = 15.5,
        .threshold_low  = 12.0,
        .anomaly_window = 3,
        .debug_rows     = 10
    };
    return params;
}

RRCFAltParams rrcf_alt_get_default_params(void)
{
    RRCFAltParams params = {
        .num_trees  = 40,
        .threshold  = 4.9,
        .debug_rows = 10
    };
    return params;
}

int rrcf_validate_param(int *value, int min, int max, int default_val)
{
    if (*value < min || *value > max) {
        printf("Warning: Value %d out of range [%d-%d], using default: %d\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}

double rrcf_validate_double(double *value, double min, double max, double default_val)
{
    if (*value < min || *value > max || isnan(*value) || isinf(*value)) {
        printf("Warning: Value %.2f out of range [%.2f-%.2f], using default: %.2f\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}

RRCFParams rrcf_get_user_params(void)
{
    RRCFParams params = rrcf_get_default_params();

    printf("\n==================================\n");
    printf("RRCF PARAMETER INPUT\n");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Number of Trees (range: 5-50, default: %d):\n", params.num_trees);
    printf("> ");
    if (scanf("%d", &params.num_trees) != 1)
        params.num_trees = rrcf_get_default_params().num_trees;
    rrcf_validate_param(&params.num_trees, 5, 50, rrcf_get_default_params().num_trees);

    printf("\nHigh Anomaly Threshold (range: 5.0-15.0, default: %.1f):\n", params.threshold_high);
    printf("> ");
    if (scanf("%lf", &params.threshold_high) != 1)
        params.threshold_high = rrcf_get_default_params().threshold_high;
    rrcf_validate_double(&params.threshold_high, 5.0, 15.0, rrcf_get_default_params().threshold_high);

    printf("\nLow Anomaly Threshold (range: 5.0-15.0, default: %.1f):\n", params.threshold_low);
    printf("> ");
    if (scanf("%lf", &params.threshold_low) != 1)
        params.threshold_low = rrcf_get_default_params().threshold_low;
    rrcf_validate_double(&params.threshold_low, 5.0, 15.0, rrcf_get_default_params().threshold_low);

    printf("\nAnomaly Window for Prediction (range: 1-10, default: %d):\n", params.anomaly_window);
    printf("> ");
    if (scanf("%d", &params.anomaly_window) != 1)
        params.anomaly_window = rrcf_get_default_params().anomaly_window;
    rrcf_validate_param(&params.anomaly_window, 1, 10, rrcf_get_default_params().anomaly_window);

    printf("\nNumber of Debug Output Rows (range: 1-50, default: %d):\n", params.debug_rows);
    printf("> ");
    if (scanf("%d", &params.debug_rows) != 1)
        params.debug_rows = rrcf_get_default_params().debug_rows;
    rrcf_validate_param(&params.debug_rows, 1, 50, rrcf_get_default_params().debug_rows);

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Num Trees: %d\n", params.num_trees);
    printf("High Threshold: %.1f\n", params.threshold_high);
    printf("Low Threshold: %.1f\n", params.threshold_low);
    printf("Anomaly Window: %d\n", params.anomaly_window);
    printf("Debug Rows: %d\n", params.debug_rows);
    printf("==================================\n\n");

    return params;
}

RRCFAltParams rrcf_alt_get_user_params(void)
{
    RRCFAltParams params = rrcf_alt_get_default_params();

    printf("\n==================================\n");
    printf("RRCF ALTERNATE PARAMETER INPUT\n");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Number of Trees (range: 10-100, default: %d):\n", params.num_trees);
    printf("> ");
    if (scanf("%d", &params.num_trees) != 1)
        params.num_trees = rrcf_alt_get_default_params().num_trees;
    rrcf_validate_param(&params.num_trees, 10, 100, rrcf_alt_get_default_params().num_trees);

    printf("\nAttack Threshold (range: 1.0-10.0, default: %.1f):\n", params.threshold);
    printf("> ");
    if (scanf("%lf", &params.threshold) != 1)
        params.threshold = rrcf_alt_get_default_params().threshold;
    rrcf_validate_double(&params.threshold, 1.0, 10.0, rrcf_alt_get_default_params().threshold);

    printf("\nNumber of Debug Output Rows (range: 1-50, default: %d):\n", params.debug_rows);
    printf("> ");
    if (scanf("%d", &params.debug_rows) != 1)
        params.debug_rows = rrcf_alt_get_default_params().debug_rows;
    rrcf_validate_param(&params.debug_rows, 1, 50, rrcf_alt_get_default_params().debug_rows);

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Num Trees: %d\n", params.num_trees);
    printf("Threshold: %.1f\n", params.threshold);
    printf("Debug Rows: %d\n", params.debug_rows);
    printf("==================================\n\n");

    return params;
}

/* ================================================================
 * Random / normalization helpers
 * ================================================================ */

double rrcf_random_double(double min, double max)
{
    return min + ((double)rand() / RAND_MAX) * (max - min);
}

double rrcf_alt_random_double(double min, double max)
{
    return min + ((double)rand() / RAND_MAX) * (max - min);
}

double rrcf_normalize(double value, double max_val)
{
    if (max_val == 0) return 0;
    return value / max_val;
}

/* ================================================================
 * Label helpers
 * ================================================================ */

int rrcf_is_attack_label(const char *label)
{
    if (!label) return 0;
    return strstr(label, "BENIGN") == NULL && strstr(label, "Benign") == NULL;
}

/* ================================================================
 * Flow scoring (CICIDS)
 * ================================================================ */

double rrcf_compute_score(const char columns[MAX_COLS][MAX_COL_LEN], int column, int num_trees)
{
    if (column <= RRCF_FLOW_COL_LABEL) return NAN;

    double flow_duration   = strtod(columns[RRCF_FLOW_COL_FLOW_DURATION], NULL);
    double total_fwd       = strtod(columns[RRCF_FLOW_COL_TOTAL_FWD_PKTS], NULL);
    double total_bwd       = strtod(columns[RRCF_FLOW_COL_TOTAL_BWD_PKTS], NULL);
    double flow_bytes_sec  = strtod(columns[RRCF_FLOW_COL_FLOW_BYTES_SEC], NULL);
    double flow_packets_sec= strtod(columns[RRCF_FLOW_COL_FLOW_PACKETS_SEC], NULL);
    double flow_iat_mean   = strtod(columns[RRCF_FLOW_COL_FLOW_IAT_MEAN], NULL);
    double flow_iat_std    = strtod(columns[RRCF_FLOW_COL_FLOW_IAT_STD], NULL);
    double packet_len_std  = strtod(columns[RRCF_FLOW_COL_PKT_LEN_STD], NULL);
    double avg_packet_size = strtod(columns[RRCF_FLOW_COL_AVG_PKT_SIZE], NULL);
    double rst_flag        = strtod(columns[RRCF_FLOW_COL_RST_FLAG], NULL);
    double ack_flag        = strtod(columns[RRCF_FLOW_COL_ACK_FLAG], NULL);

    if (isnan(flow_bytes_sec) || isinf(flow_bytes_sec)) return NAN;
    if (isnan(flow_packets_sec) || isinf(flow_packets_sec)) return NAN;

    double n1 = log(1 + flow_duration);
    double n2 = log(1 + flow_bytes_sec);
    double n3 = log(1 + flow_packets_sec);
    double n4 = avg_packet_size / 1500.0;
    double n5 = log(1 + flow_iat_mean);
    double n6 = log(1 + flow_iat_std);
    double n7 = packet_len_std / 1000.0;
    double flow_balance = fabs(total_fwd - total_bwd) / (total_fwd + total_bwd + 1);

    double anomaly_score = 0.0;

    /* Single pass over trees, no extra round and no random offsets */
    for (int t = 0; t < num_trees; t++) {
        double score = 0.0;

        double cut1 = rrcf_random_double(4, 10);
        double cut2 = rrcf_random_double(3, 9);
        double cut3 = rrcf_random_double(2, 8);

        if (n1 > cut1) score += 1.5;
        if (n2 > cut2) score += 2.0;
        if (n3 > cut3) score += 2.5;

        score += (flow_balance * 2.0);
        score += (n5 * 0.5);
        score += (n6 * 0.5);
        score += (n7 * 1.0);
        score += (rst_flag * 5.0);
        score += (ack_flag * 0.3);
        score += (n4 * 0.8);

        anomaly_score += score;
    }

    anomaly_score /= num_trees;
    return anomaly_score;
}

/* ================================================================
 * Confusion matrix / metrics / debug
 * ================================================================ */

void rrcf_update_confusion_matrix(
    int actual_attack,
    int predicted_attack,
    int *TP,
    int *TN,
    int *FP,
    int *FN
)
{
    if (actual_attack && predicted_attack) (*TP)++;
    else if (!actual_attack && !predicted_attack) (*TN)++;
    else if (!actual_attack && predicted_attack) (*FP)++;
    else if (actual_attack && !predicted_attack) (*FN)++;
}

void rrcf_print_debug_row(
    int row_count,
    double score,
    int actual_attack,
    int predicted_attack,
    int debug_limit
)
{
    if (row_count <= debug_limit) {
        printf("\nROW %d\n", row_count);
        printf("Anomaly Score : %.4f\n", score);
        printf("Actual        : %s\n", actual_attack ? "ATTACK" : "BENIGN");
        printf("Prediction    : %s\n", predicted_attack ? "ATTACK" : "BENIGN");
    }
}

void rrcf_calculate_metrics(
    int TP, int TN, int FP, int FN,
    double *accuracy, double *precision,
    double *recall, double *f1
)
{
    int total = TP + TN + FP + FN;
    if (total == 0) {
        *accuracy  = 0;
        *precision = 0;
        *recall    = 0;
        *f1        = 0;
        return;
    }

    *accuracy  = ((double)(TP + TN) / total) * 100;
    *precision = (TP + FP) == 0 ? 0 : ((double)TP / (TP + FP));
    *recall    = (TP + FN) == 0 ? 0 : ((double)TP / (TP + FN));
    *f1        = (*precision + *recall) == 0 ? 0 : (2 * *precision * *recall) / (*precision + *recall);
}

size_t rrcf_get_memory_usage_kb(void)
{
    PROCESS_MEMORY_COUNTERS memCounter;
    GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter));
    return memCounter.WorkingSetSize / 1024;
}

/* ================================================================
 * Alternate TS mode helpers (RRCFAlt)
 * ================================================================ */

RRCFTimeSeriesRow rrcf_alt_get_default_row(void)
{
    RRCFTimeSeriesRow row;
    memset(&row, 0, sizeof(row));
    return row;
}

void rrcf_alt_compute_features(RRCFTimeSeriesRow *row,
                               const char columns[MAX_COLS][MAX_COL_LEN],
                               int column_count)
{
    if (!row || column_count <= RRCF_TS_COL_LABEL) return;

    row->duration   = atof(columns[RRCF_TS_COL_DURATION]);
    row->orig_bytes = atof(columns[RRCF_TS_COL_ORIG_BYTES]);
    row->resp_bytes = atof(columns[RRCF_TS_COL_RESP_BYTES]);
    row->orig_pkts  = atof(columns[RRCF_TS_COL_ORIG_PKTS]);
    row->resp_pkts  = atof(columns[RRCF_TS_COL_RESP_PKTS]);

    row->imbalance =
        fabs(row->orig_pkts - row->resp_pkts) /
        (row->orig_pkts + row->resp_pkts + 1);

    strncpy(row->label, columns[RRCF_TS_COL_LABEL], sizeof(row->label) - 1);
    row->label[sizeof(row->label) - 1] = '\0';

    row->actual_attack =
        (strstr(row->label, "Benign") == NULL) &&
        (strstr(row->label, "BENIGN") == NULL);
}

double rrcf_alt_compute_anomaly_score(const RRCFTimeSeriesRow *row, int num_trees)
{
    double n1 = log(1 + row->duration);
    double n2 = log(1 + row->orig_bytes);
    double n3 = log(1 + row->resp_bytes);
    double n4 = log(1 + row->orig_pkts);
    double n5 = log(1 + row->resp_pkts);
    double anomaly_score = 0;

    for (int t = 0; t < num_trees; t++) {
        double score = 0;
        double cut1 = rrcf_alt_random_double(1, 8);
        double cut2 = rrcf_alt_random_double(1, 8);
        double cut3 = rrcf_alt_random_double(1, 8);

        if (n1 > cut1) score += 1.0;
        if (n2 > cut2) score += 3.5;
        if (n3 > cut3) score += 3.0;

        score += (n4 * 2.0);
        score += (n5 * 1.8);
        score += (row->imbalance * 7.0);
        score += rrcf_alt_random_double(0, 0.5);

        anomaly_score += score;
    }

    return anomaly_score / num_trees;
}

int rrcf_alt_predict_attack(double anomaly_score, double threshold)
{
    return anomaly_score > threshold;
}

void rrcf_alt_update_confusion_matrix(
    int actual_attack,
    int predicted_attack,
    int *TP,
    int *TN,
    int *FP,
    int *FN
)
{
    if (actual_attack && predicted_attack) (*TP)++;
    else if (!actual_attack && !predicted_attack) (*TN)++;
    else if (!actual_attack && predicted_attack) (*FP)++;
    else if (actual_attack && !predicted_attack) (*FN)++;
}

void rrcf_alt_print_row_debug(int row_count,
                              const RRCFTimeSeriesRow *row,
                              int debug_limit)
{
    if (row_count > debug_limit) return;

    printf("\nROW %d\n", row_count);
    printf("Anomaly Score : %.4f\n", row->anomaly_score);
    printf("Actual        : %s\n", row->actual_attack ? "ATTACK" : "BENIGN");
    printf("Prediction    : %s\n", row->predicted_attack ? "ATTACK" : "BENIGN");
}

void rrcf_alt_print_final_results(
    int row_count,
    int anomaly_count,
    int TP,
    int TN,
    int FP,
    int FN,
    clock_t start,
    clock_t end
)
{
    int total = TP + TN + FP + FN;
    if (total == 0) {
        printf("\nERROR: No valid rows processed!\n");
        return;
    }

    double accuracy  = ((double)(TP + TN) / total) * 100;
    double precision = (TP + FP) == 0 ? 0 : ((double)TP / (TP + FP));
    double recall    = (TP + FN) == 0 ? 0 : ((double)TP / (TP + FN));
    double f1        = (precision + recall) == 0 ? 0 : (2 * precision * recall) / (precision + recall);
    double cpu_time  = ((double)(end - start)) / CLOCKS_PER_SEC;

    PROCESS_MEMORY_COUNTERS memCounter;
    GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter));
    SIZE_T memory = memCounter.WorkingSetSize / 1024;

    printf("\n==================================\n");
    printf("RRCF ALTERNATE IDS RESULTS\n");
    printf("==================================\n");
    printf("Rows Processed : %d\n", row_count);
    printf("Anomalies      : %d\n", anomaly_count);
    printf("\nTP : %d", TP);
    printf("\nTN : %d", TN);
    printf("\nFP : %d", FP);
    printf("\nFN : %d\n", FN);
    printf("\nAccuracy  : %.2f%%", accuracy);
    printf("\nPrecision : %.4f", precision);
    printf("\nRecall    : %.4f", recall);
    printf("\nF1 Score  : %.4f\n", f1);
    printf("\nCPU Time Used : %.4f seconds", cpu_time);
    printf("\nMemory Usage  : %zu KB\n", memory);
    printf("==================================\n");
}

/* ================================================================
 * Framework-facing RRCF context and plugin API
 * ================================================================ */

void *rrcf_init(
    const ParamList *params,
    RunMode mode){
    RRCFCtx *ctx = (RRCFCtx *)calloc(1, sizeof(RRCFCtx));
    if (!ctx) return NULL;

    ctx->mode = mode;

    if (mode == MODE_FLOW) {
        ctx->flow_params = rrcf_get_default_params();
        ctx->flow_params.num_trees =
            (int)param_get(params, "num_trees", ctx->flow_params.num_trees);
        ctx->flow_params.threshold_high =
            param_get(params, "threshold_high", ctx->flow_params.threshold_high);
        ctx->flow_params.threshold_low =
            param_get(params, "threshold_low", ctx->flow_params.threshold_low);
        ctx->flow_params.anomaly_window =
            (int)param_get(params, "anomaly_window", ctx->flow_params.anomaly_window);
        ctx->flow_params.debug_rows =
            (int)param_get(params, "debug_rows", ctx->flow_params.debug_rows);
    } else {
        ctx->ts_params = rrcf_alt_get_default_params();
        ctx->ts_params.num_trees =
            (int)param_get(params, "num_trees", ctx->ts_params.num_trees);
        ctx->ts_params.threshold =
            param_get(params, "threshold", ctx->ts_params.threshold);
        ctx->ts_params.debug_rows =
            (int)param_get(params, "debug_rows", ctx->ts_params.debug_rows);
    }

    ctx->row_count        = 0;
    ctx->recent_anomalies = 0;

    return ctx;
}

void rrcf_destroy(void *ctx)
{
    free(ctx);
}
void rrcf_plugin_destroy(void *ctxp)
{
    rrcf_destroy(ctxp);
}

/*
 * rrcf_update_row()
 *   Internal helper: process one row and fill AlgoResult.
 *   Framework calls the public plugin wrapper below.
 */
 AlgoResult rrcf_update_row(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count)
{
    RRCFCtx *ctx = (RRCFCtx *)ctxp;

    AlgoResult result =
{
    .prediction = 0,
    .actual = -1,
    .anomaly_score = 0.0f
};

    if (!ctx || column_count <= 0)
        return result;

    ctx->row_count++;

    if (ctx->mode == MODE_FLOW) {
        if (column_count <= RRCF_FLOW_COL_LABEL)
            return result;

        char temp[MAX_COLS][MAX_COL_LEN];
        for (int i = 0; i < column_count && i < MAX_COLS; i++) {
            strncpy(temp[i], columns[i], MAX_COL_LEN - 1);
            temp[i][MAX_COL_LEN - 1] = '\0';
        }

        double score = rrcf_compute_score(temp, column_count, ctx->flow_params.num_trees);
        ctx->last_score = score;
        if (isnan(score) || isinf(score))
            return result;

        const char *label = columns[RRCF_FLOW_COL_LABEL];
        int actual_attack = rrcf_is_attack_label(label);
        int predicted_attack = 0;

        if (score > ctx->flow_params.threshold_high) {
    ctx->recent_anomalies += 2;
} else if (score > ctx->flow_params.threshold_low) {
    ctx->recent_anomalies += 1;
}

/* Stronger decay: subtract 2 instead of 1, but never below 0 */
if (ctx->recent_anomalies > 0) {
    ctx->recent_anomalies -= 2;
    if (ctx->recent_anomalies < 0)
        ctx->recent_anomalies = 0;
}

/* Require a slightly larger window, or adjust anomaly_window up */
if (ctx->recent_anomalies >= ctx->flow_params.anomaly_window)
    predicted_attack = 1;

        result.prediction    = predicted_attack;
        result.actual        = actual_attack;
        result.anomaly_score = score;

        if (ctx->row_count <= ctx->flow_params.debug_rows) {
            rrcf_print_debug_row(
                ctx->row_count,
                score,
                actual_attack,
                predicted_attack,
                ctx->flow_params.debug_rows
            );
        }

    } else {
        if (column_count <= RRCF_TS_COL_LABEL)
            return result;

        RRCFTimeSeriesRow row = rrcf_alt_get_default_row();
        char temp[MAX_COLS][MAX_COL_LEN];
        for (int i = 0; i < column_count && i < MAX_COLS; i++) {
            strncpy(temp[i], columns[i], MAX_COL_LEN - 1);
            temp[i][MAX_COL_LEN - 1] = '\0';
        }

        rrcf_alt_compute_features(&row, temp, column_count);
        row.anomaly_score =
            rrcf_alt_compute_anomaly_score(&row, ctx->ts_params.num_trees);
        ctx->last_score = row.anomaly_score;
            row.predicted_attack =
            rrcf_alt_predict_attack(row.anomaly_score, ctx->ts_params.threshold);

        result.prediction    = row.predicted_attack;
        result.actual        = row.actual_attack;
        result.anomaly_score = row.anomaly_score;

        if (ctx->row_count <= ctx->ts_params.debug_rows) {
            rrcf_alt_print_row_debug(
                ctx->row_count,
                &row,
                ctx->ts_params.debug_rows
            );
        }
    }

    return result;
}

/* ================================================================
 * Standalone runners (for CLI testing)
 * ================================================================ */
float rrcf_score(void *ctxp)
{
    RRCFCtx *ctx = (RRCFCtx *)ctxp;

    if (!ctx)
        return 0.0f;

    return (float)ctx->last_score;
}
/* (Standalone disabled) */

/* ================================================================
 * Framework Plugin Wrapper (AlgoOps)
 * ================================================================ */




void *rrcf_interface_init(const AlgorithmConfig *config, schema_t schema) {
    (void)config;
    RunMode mode = (schema == SCHEMA_TIMESERIES) ? MODE_TS : MODE_FLOW;
    return rrcf_init(NULL, mode);
}

void rrcf_interface_train(void *state, const Sample *samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        char temp[1024];
        strncpy(temp, samples[i].raw_csv_line, sizeof(temp) - 1);
        temp[sizeof(temp)-1] = '\0';
        
        char columns[MAX_COLS][MAX_COL_LEN];
        int c = rrcf_parse_columns(temp, columns, MAX_COLS);
        
        rrcf_update_row(state, columns, c);
    }
}

Prediction rrcf_interface_predict(void *state, const Sample *sample) {
    Prediction p = {0, 0.0f};
    char temp[1024];
    strncpy(temp, sample->raw_csv_line, sizeof(temp) - 1);
    temp[sizeof(temp)-1] = '\0';
    
    char columns[MAX_COLS][MAX_COL_LEN];
    int c = rrcf_parse_columns(temp, columns, MAX_COLS);
    
    AlgoResult res = rrcf_update_row(state, columns, c);
    p.score = res.anomaly_score;
    p.y_pred = res.prediction;
    return p;
}

void rrcf_interface_cleanup(void *state) {
    rrcf_destroy(state);
}

const algo_interface_t rrcf_interface = {
    .name = "RRCF",
    .init = rrcf_interface_init,
    .train = rrcf_interface_train,
    .predict = rrcf_interface_predict,
    .cleanup = rrcf_interface_cleanup
};