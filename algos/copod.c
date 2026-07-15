/******************************************************************************
 * File: copod.c
 *
 * Purpose:
 * Implements the COPOD anomaly detection algorithm.
 * It extracts and transforms raw feature columns using a safe log(1+x)
 * normalization. The model calculates an aggregated anomaly score per sample.
 ******************************************************************************/

#include "copod.h"
#include "../benchmark/benchmark.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * copod_log1p_safe()
 *
 * Safely computes log(1+x) while avoiding negative domain errors.
 * Used for feature transformation to stabilize variance in the empirical
 * copula calculation.
 *
 * Parameters:
 *   x - Input value.
 *
 * Return:
 *   log(1 + max(0, x))
 */
static double copod_log1p_safe(double x)
{
    if (x < 0) x = 0;
    return log(1.0 + x);
}

/* ================================================================
 * Parameter helpers
 * ================================================================ */

COPODParams copod_get_default_params(RunMode mode)
{
    COPODParams params;
    params.mode = mode;

    if (mode == MODE_FLOW) {
        params.max_rows   = 100000;
        params.percentile = 90;  /* kept for batch COPOD, not used here */
        params.debug_rows = 10;
    } else {
        params.max_rows   = 20000;
        params.percentile = 80;
        params.debug_rows = 10;
    }

    return params;
}

int copod_validate_param(int *value, int min, int max, int default_val)
{
    if (*value < min || *value > max) {
        printf("Warning: Value %d out of range [%d-%d], using default: %d\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}

COPODParams copod_get_user_params(RunMode mode)
{
    COPODParams params = copod_get_default_params(mode);

    printf("\n==================================\n");
    printf("COPOD PARAMETER INPUT\n");
    printf("Mode: %s\n", mode == MODE_FLOW ? "FLOW" : "TIME SERIES");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Maximum Rows to Process (default: %d):\n", params.max_rows);
    printf("> ");
    if (scanf("%d", &params.max_rows) != 1)
        params.max_rows = copod_get_default_params(mode).max_rows;
    copod_validate_param(&params.max_rows, 1000, 500000,
                         copod_get_default_params(mode).max_rows);

    printf("\nPercentile for Threshold (range: 50-99, default: %d):\n", params.percentile);
    printf("> ");
    if (scanf("%d", &params.percentile) != 1)
        params.percentile = copod_get_default_params(mode).percentile;
    copod_validate_param(&params.percentile, 50, 99,
                         copod_get_default_params(mode).percentile);

    printf("\nNumber of Debug Output Rows (range: 1-50, default: %d):\n", params.debug_rows);
    printf("> ");
    if (scanf("%d", &params.debug_rows) != 1)
        params.debug_rows = copod_get_default_params(mode).debug_rows;
    copod_validate_param(&params.debug_rows, 1, 50,
                         copod_get_default_params(mode).debug_rows);

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Max Rows   : %d\n", params.max_rows);
    printf("Percentile : %d\n", params.percentile);
    printf("Debug Rows : %d\n", params.debug_rows);
    printf("==================================\n\n");

    return params;
}

/*=========================================================
                CSV and Feature Extraction
=========================================================*/

/*
 * copod_safe_atof()
 *
 * Safely converts a string to double, handling NULL pointers.
 *
 * Parameters:
 *   s - Null-terminated string.
 *
 * Return:
 *   Parsed double, or 0.0 if string is NULL.
 */
double copod_safe_atof(const char *s)
{
    return s ? atof(s) : 0.0;
}

int copod_is_benign(const char *label)
{
    return label &&
           (strstr(label, "Benign") != NULL || strstr(label, "BENIGN") != NULL);
}

int copod_parse_row(char *line,
                    char columns[MAX_COLS][MAX_COL_LEN],
                    int *col_count)
{
    char temp[MAX_LINE];
    strncpy(temp, line, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';

    char *token = strtok(temp, ",");
    int c = 0;

    while (token != NULL && c < MAX_COLS) {
        strncpy(columns[c], token, MAX_COL_LEN - 1);
        columns[c][MAX_COL_LEN - 1] = '\0';
        token = strtok(NULL, ",");
        c++;
    }

    *col_count = c;
    return 1;
}

/*
 * copod_extract_flow_features()
 *
 * Extracts and normalizes features from a Flow schema row.
 * Uses log1p scaling and composite aggregations to prepare the data
 * for scoring.
 *
 * Parameters:
 *   columns   - 2D array of parsed CSV columns.
 *   col_count - Total number of columns.
 *   row       - Output pointer to the structured COPODFlowRow.
 *
 * Return:
 *   None
 */
void copod_extract_flow_features(
    const char columns[MAX_COLS][MAX_COL_LEN],
    int col_count,
    COPODFlowRow *row)
{
    if (!row || col_count <= COPOD_FLOW_COL_LABEL) return;

    double duration       = copod_safe_atof(columns[COPOD_FLOW_COL_DURATION]);
    double total_fwd      = copod_safe_atof(columns[COPOD_FLOW_COL_TOTAL_FWD_PKTS]);
    double total_bwd      = copod_safe_atof(columns[COPOD_FLOW_COL_TOTAL_BWD_PKTS]);
    double flow_bytes_sec = copod_safe_atof(columns[COPOD_FLOW_COL_FLOW_BYTES_SEC]);
    double flow_pkts_sec  = copod_safe_atof(columns[COPOD_FLOW_COL_FLOW_PKTS_SEC]);
    double flow_iat_mean  = copod_safe_atof(columns[COPOD_FLOW_COL_FLOW_IAT_MEAN]);
    double flow_iat_std   = copod_safe_atof(columns[COPOD_FLOW_COL_FLOW_IAT_STD]);
    double pkt_len_std    = copod_safe_atof(columns[COPOD_FLOW_COL_PKT_LEN_STD]);
    double rst_flag       = copod_safe_atof(columns[COPOD_FLOW_COL_RST_FLAG]);
    double ack_flag       = copod_safe_atof(columns[COPOD_FLOW_COL_ACK_FLAG]);
    double avg_pkt_size   = copod_safe_atof(columns[COPOD_FLOW_COL_AVG_PKT_SIZE]);

    row->f[0] = copod_log1p_safe(duration);
    row->f[1] = copod_log1p_safe(flow_bytes_sec);
    row->f[2] = copod_log1p_safe(flow_pkts_sec);
    row->f[3] = copod_log1p_safe(flow_iat_mean);
    row->f[4] = copod_log1p_safe(flow_iat_std);
    row->f[5] = copod_log1p_safe(pkt_len_std);
    row->f[6] = copod_log1p_safe(avg_pkt_size)
                + rst_flag + ack_flag + fabs(total_fwd - total_bwd);

    row->actual_attack = !copod_is_benign(columns[COPOD_FLOW_COL_LABEL]);
}

/*
 * copod_extract_ts_features()
 *
 * Extracts and normalizes features from a Time-Series schema row.
 * Applies log1p scaling to byte and packet counts.
 *
 * Parameters:
 *   columns   - 2D array of parsed CSV columns.
 *   col_count - Total number of columns.
 *   row       - Output pointer to the structured COPODTSRow.
 *
 * Return:
 *   None
 */
void copod_extract_ts_features(
    const char columns[MAX_COLS][MAX_COL_LEN],
    int col_count,
    COPODTSRow *row)
{
    if (!row || col_count <= COPOD_TS_COL_LABEL) return;

    row->f[0] = copod_log1p_safe(
        copod_safe_atof(columns[COPOD_TS_COL_DURATION]));
    row->f[1] = copod_log1p_safe(
        copod_safe_atof(columns[COPOD_TS_COL_ORIG_BYTES]));
    row->f[2] = copod_log1p_safe(
        copod_safe_atof(columns[COPOD_TS_COL_RESP_BYTES]));
    row->f[3] = copod_log1p_safe(
        copod_safe_atof(columns[COPOD_TS_COL_ORIG_PKTS]));
    row->f[4] = copod_log1p_safe(
        copod_safe_atof(columns[COPOD_TS_COL_RESP_PKTS]));

    row->actual_attack = !copod_is_benign(columns[COPOD_TS_COL_LABEL]);
}

/* ================================================================
 * Confusion matrix / metrics (batch mode helpers)
 * ================================================================ */

void copod_update_confusion_matrix(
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

void copod_print_results(
    const char *title,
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

    double accuracy  = ((double)(TP + TN) / total) * 100.0;
    double precision = (TP + FP) == 0 ? 0 : ((double)TP / (TP + FP));
    double recall    = (TP + FN) == 0 ? 0 : ((double)TP / (TP + FN));
    double f1        = (precision + recall) == 0 ? 0 :
                       (2 * precision * recall) / (precision + recall);
    double cpu_time  = ((double)(end - start)) / CLOCKS_PER_SEC;

    #ifdef _WIN32

    PROCESS_MEMORY_COUNTERS memCounter;
    GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter));
    size_t memory = (size_t)(memCounter.WorkingSetSize / 1024);

    #else

    size_t memory = 0;

    FILE *fp = fopen("/proc/self/status", "r");
    if (fp) {
        char line[256];

        while (fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "VmRSS:", 6) == 0) {
                sscanf(line + 6, "%zu", &memory);
                break;
            }
        }

        fclose(fp);
    }

    #endif
    printf("\n==================================\n");
    printf("%s RESULTS\n", title);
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

/* (Standalone disabled) */

/*=========================================================
                Framework-Facing COPOD Context
=========================================================*/

/*
 * copod_init()
 *
 * Initializes the COPOD model state and parses overrides from the config.
 *
 * Parameters:
 *   params - Framework parameter list.
 *   mode   - Dataset schema mode (FLOW or TS).
 *
 * Return:
 *   Opaque pointer to the COPODCtx, or NULL on failure.
 */
void *copod_init(const ParamList *params, RunMode mode)
{
    COPODCtx *ctx = (COPODCtx *)track_calloc(1, sizeof(COPODCtx));
    if (!ctx) return NULL;

    ctx->mode   = mode;
    ctx->params = copod_get_default_params(mode);

    if (params) {
        ctx->params.max_rows =
            (int)param_get(params, "max_rows", (double)ctx->params.max_rows);
        ctx->params.percentile =
            (int)param_get(params, "percentile", (double)ctx->params.percentile);
        ctx->params.debug_rows =
            (int)param_get(params, "debug_rows", (double)ctx->params.debug_rows);
    }

    ctx->row_count  = 0;
    ctx->last_score = 0.0f;

    return ctx;
}

/*
 * copod_destroy()
 *
 * Frees the COPOD model state.
 *
 * Parameters:
 *   ctxp - Opaque pointer to COPODCtx.
 *
 * Return:
 *   None
 */
void copod_destroy(void *ctxp)
{
    if (ctxp)
        track_free(ctxp, sizeof(COPODCtx));
}

/*
 * copod_update()
 *
 * Framework per-row update:
 * - extracts features for the row
 * - computes a simple aggregated score (average of transformed features)
 * - stores ctx->last_score
 * - predicts attack with a fixed cutoff (tunable)
 *
 * Parameters:
 *   ctxp         - Opaque pointer to the COPODCtx.
 *   columns      - Array of parsed CSV columns for the current row.
 *   column_count - Number of columns parsed.
 *
 * Return:
 *   AlgoResult struct containing the prediction, actual label, and score.
 */
AlgoResult copod_update(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count)
{
    COPODCtx  *ctx = (COPODCtx *)ctxp;
    AlgoResult result =
    {
        .prediction    = 0,
        .actual        = -1,
        .anomaly_score = 0.0f
    };

    if (!ctx || column_count <= 0)
        return result;

    ctx->row_count++;

    if (ctx->mode == MODE_FLOW) {
        if (column_count <= COPOD_FLOW_COL_LABEL)
            return result;

        COPODFlowRow row = {0};
        copod_extract_flow_features(
            (const char (*)[MAX_COL_LEN])columns,
            column_count,
            &row
        );

        double score = 0.0;
        for (int j = 0; j < COPOD_FLOW_NUM_FEATURES; j++) {
            score += row.f[j];
        }
        score /= COPOD_FLOW_NUM_FEATURES;

        ctx->last_score = (float)score;

        const char *label = columns[COPOD_FLOW_COL_LABEL];
        int actual_attack    = !copod_is_benign(label);
        int predicted_attack = (score > 10.0); /* fixed cutoff; tune if needed */

        result.actual        = actual_attack;
        result.prediction    = predicted_attack;
        result.anomaly_score = score;

        if (ctx->row_count <= ctx->params.debug_rows) {
            printf("\nROW %d\n", ctx->row_count);
            printf("COPOD Score   : %.4f\n", score);
            printf("Actual        : %s\n", actual_attack ? "ATTACK" : "BENIGN");
            printf("Prediction    : %s\n", predicted_attack ? "ATTACK" : "BENIGN");
        }

    } else { /* MODE_TS */
        if (column_count <= COPOD_TS_COL_LABEL)
            return result;

        COPODTSRow row = {0};
        copod_extract_ts_features(
            (const char (*)[MAX_COL_LEN])columns,
            column_count,
            &row
        );

        double score = 0.0;
        for (int j = 0; j < COPOD_TS_NUM_FEATURES; j++) {
            score += row.f[j];
        }
        score /= COPOD_TS_NUM_FEATURES;

        ctx->last_score = (float)score;

        const char *label = columns[COPOD_TS_COL_LABEL];
        int actual_attack    = !copod_is_benign(label);
        int predicted_attack = (score > 1.0); /* simple cutoff */

        result.actual        = actual_attack;
        result.prediction    = predicted_attack;
        result.anomaly_score = score;

        if (ctx->row_count <= ctx->params.debug_rows) {
            printf("\nROW %d\n", ctx->row_count);
            printf("COPOD Score   : %.4f\n", score);
            printf("Actual        : %s\n", actual_attack ? "ATTACK" : "BENIGN");
            printf("Prediction    : %s\n", predicted_attack ? "ATTACK" : "BENIGN");
        }
    }

    return result;
}

/*
 * copod_model_bytes()
 *
 * Reports the total memory footprint of the current COPOD instance.
 *
 * Parameters:
 *   ctxp - Opaque pointer to the COPODCtx.
 *
 * Return:
 *   Size in bytes.
 */
size_t copod_model_bytes(void *ctxp)
{
    (void)ctxp;
    return sizeof(COPODCtx);
}

void *copod_interface_init(const AlgorithmConfig *config, schema_t schema) {
    RunMode mode = (schema == SCHEMA_TIMESERIES) ? MODE_TS : MODE_FLOW;
    COPODCtx *ctx = (COPODCtx *)copod_init(NULL, mode);
    if (ctx && config) {
        ctx->params.max_rows = config->copod.max_rows;
        ctx->params.percentile = config->copod.percentile;
        ctx->params.debug_rows = config->copod.debug_rows;
    }
    return ctx;
}

void copod_interface_train(void *state, const Sample *samples, size_t count) {
    for(size_t i = 0; i < count; i++) {
        char temp[1024];
        strncpy(temp, samples[i].raw_csv_line, sizeof(temp) - 1);
        temp[sizeof(temp)-1] = '\0';
        
        char columns[MAX_COLS][MAX_COL_LEN];
        char *ptr = temp;
        int c = 0;
        while (*ptr && c < MAX_COLS) {
            char *start = ptr;
            while (*ptr && *ptr != ',' && *ptr != '\n') ptr++;
            if (*ptr) {
                *ptr = '\0';
                ptr++;
            }
            strncpy(columns[c], start, MAX_COL_LEN - 1);
            columns[c][MAX_COL_LEN - 1] = '\0';
            c++;
        }
        
        copod_update(state, columns, c);
    }
}

Prediction copod_interface_predict(void *state, const Sample *sample) {
    Prediction p = {0, 0.0f};
    char temp[1024];
    strncpy(temp, sample->raw_csv_line, sizeof(temp) - 1);
    temp[sizeof(temp)-1] = '\0';
    
    char columns[MAX_COLS][MAX_COL_LEN];
    char *ptr = temp;
    int c = 0;
    while (*ptr && c < MAX_COLS) {
        char *start = ptr;
        while (*ptr && *ptr != ',' && *ptr != '\n') ptr++;
        if (*ptr) {
            *ptr = '\0';
            ptr++;
        }
        strncpy(columns[c], start, MAX_COL_LEN - 1);
        columns[c][MAX_COL_LEN - 1] = '\0';
        c++;
    }
    
    AlgoResult res = copod_update(state, columns, c);
    p.score = res.anomaly_score;
    p.y_pred = res.prediction;
    return p;
}

void copod_interface_cleanup(void *state) {
    copod_destroy(state);
}

const algo_interface_t copod_interface = {
    .name = "COPOD",
    .init = copod_interface_init,
    .train = copod_interface_train,
    .predict = copod_interface_predict,
    .cleanup = copod_interface_cleanup
};
