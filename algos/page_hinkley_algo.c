/*
 * page_hinkley_algo.c
 *
 * Author: Vanshika Vishnawat
 * Description:
 *   Framework-compatible Page-Hinkley implementation for both the CICIDS
 *   flow dataset and the time-series dataset.
 */

#include "page_hinkley.h"
#include "page_hinkley.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include <psapi.h>

/* ============================================================
 * Metrics & memory helpers (still shared)
 * ============================================================ */

void ph_calculate_metrics(
    int TP,
    int TN,
    int FP,
    int FN,
    double *accuracy,
    double *precision,
    double *recall,
    double *f1)
{
    int total = TP + TN + FP + FN;
    if (total == 0) {
        *accuracy  = 0.0;
        *precision = 0.0;
        *recall    = 0.0;
        *f1        = 0.0;
        return;
    }

    *accuracy  = ((double)(TP + TN) / total) * 100.0;
    *precision = (TP + FP) == 0 ? 0.0 : ((double)TP / (TP + FP));
    *recall    = (TP + FN) == 0 ? 0.0 : ((double)TP / (TP + FN));
    *f1        = (*precision + *recall) == 0.0 ? 0.0 :
                 (2.0 * *precision * *recall) / (*precision + *recall);
}

size_t ph_get_memory_usage_kb(void)
{
    PROCESS_MEMORY_COUNTERS memCounter;
    GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter));
    return memCounter.WorkingSetSize / 1024;
}

/* ============================================================
 * Default params (still useful for init)
 * ============================================================ */

PageHinkleyParams ph_get_default_params(void)
{
    PageHinkleyParams p;

    p.min_instances = 70;
    p.threshold     = 38.0;
    p.alpha         = 0.81;
    p.delta         = 0.0001;
    p.debug_rows    = 10;

    return p;
}

PageHinkleySimpleParams ph_simple_get_default_params(void)
{
    PageHinkleySimpleParams p;

    p.min_instances   = 100;
    p.threshold       = 0.38;
    p.delta           = 0.00005;
    p.alpha           = 0.80;
    p.attack_window   = 500;
    p.debug_rows      = 10;

    return p;
}

/* (Standalone disabled) */

/* ================================================================
 * Framework Plugin Wrapper (uses the same inlined logic)
 * ================================================================ */

void *page_hinkley_init(
    const ParamList *params,
    RunMode mode)
{
    PageHinkleyCtx *ctx =
        (PageHinkleyCtx *)calloc(1, sizeof(PageHinkleyCtx));

    if (!ctx)
        return NULL;

    ctx->mode = mode;

    if (mode == MODE_FLOW) {
        ctx->flow_params = ph_get_default_params();

        ctx->flow_params.min_instances =
            (int)param_get(params, "min_instances",
                           ctx->flow_params.min_instances);

        ctx->flow_params.threshold =
            param_get(params, "threshold",
                      ctx->flow_params.threshold);

        ctx->flow_params.alpha =
            param_get(params, "alpha",
                      ctx->flow_params.alpha);

        ctx->flow_params.delta =
            param_get(params, "delta",
                      ctx->flow_params.delta);

        ctx->flow_params.debug_rows =
            (int)param_get(params, "debug_rows",
                           ctx->flow_params.debug_rows);
    } else {
        ctx->ts_params = ph_simple_get_default_params();

        ctx->ts_params.min_instances =
            (int)param_get(params, "min_instances",
                           ctx->ts_params.min_instances);

        ctx->ts_params.threshold =
            param_get(params, "threshold",
                      ctx->ts_params.threshold);

        ctx->ts_params.delta =
            param_get(params, "delta",
                      ctx->ts_params.delta);

        ctx->ts_params.alpha =
            param_get(params, "alpha",
                      ctx->ts_params.alpha);

        ctx->ts_params.attack_window =
            (int)param_get(params, "attack_window",
                           ctx->ts_params.attack_window);

        ctx->ts_params.debug_rows =
            (int)param_get(params, "debug_rows",
                           ctx->ts_params.debug_rows);
    }

    ctx->mean               = 0.0;
    ctx->cumulative_sum     = 0.0;
    ctx->min_cumulative_sum = 0.0;
    ctx->remaining_attack_window = 0;
    ctx->row_count   = 0;
    ctx->drift_points= 0;

    return ctx;
}

AlgoResult page_hinkley_update(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count)
{
    AlgoResult result;
    result.prediction    = 0;
    result.actual        = -1;
    result.anomaly_score = 0.0f;

    PageHinkleyCtx *ctx = (PageHinkleyCtx *)ctxp;
    if (!ctx || column_count <= 0)
        return result;

    ctx->row_count++;

    if (ctx->mode == MODE_FLOW) {
        if (column_count <= PH_FLOW_COL_LABEL)
            return result;

        double total_fwd_pkts, total_bwd_pkts;
        double flow_bytes_sec, flow_packets_sec;
        double flow_iat_mean, flow_iat_std;
        double packet_len_mean, packet_len_std;
        double rst_flag, psh_flag, ack_flag;
        double down_up_ratio, avg_packet_size;

        /* inline feature extraction using the same indices as standalone */
        total_fwd_pkts   = atof(columns[2]);
        total_bwd_pkts   = atof(columns[3]);

        flow_bytes_sec   = atof(columns[14]);
        flow_packets_sec = atof(columns[15]);

        flow_iat_mean    = atof(columns[16]);
        flow_iat_std     = atof(columns[17]);

        packet_len_mean  = atof(columns[40]);
        packet_len_std   = atof(columns[41]);

        rst_flag         = atof(columns[45]);
        psh_flag         = atof(columns[47]);
        ack_flag         = atof(columns[48]);

        down_up_ratio    = atof(columns[51]);
        avg_packet_size  = atof(columns[52]);

        if (isinf(flow_bytes_sec) || isnan(flow_bytes_sec))
            return result;
        if (isinf(flow_packets_sec) || isnan(flow_packets_sec))
            return result;

        double n1, n2, n3, n4, n5, n6, n7;
        n1 = log(1 + flow_bytes_sec);
        n2 = log(1 + flow_packets_sec);
        n3 = log(1 + flow_iat_mean);
        n4 = log(1 + flow_iat_std);
        n5 = packet_len_mean / 1500.0;
        n6 = packet_len_std  / 1000.0;
        n7 = avg_packet_size / 1500.0;

        double flow_balance =
            fabs(total_fwd_pkts - total_bwd_pkts) /
            (total_fwd_pkts + total_bwd_pkts + 1);

        double value =
            1.5 * n1 +
            2.0 * n2 +
            1.0 * n3 +
            1.0 * n4 +
            1.0 * n5 +
            0.5 * n6 +
            0.5 * n7 +
            20.0 * rst_flag +
            6.0 * psh_flag +
            10.0 * flow_balance +
            8.0 * down_up_ratio;

        if (isinf(value) || isnan(value))
            return result;

        const char *label = columns[PH_FLOW_COL_LABEL];
        int actual_attack = strstr(label, "BENIGN") == NULL;

        ctx->mean =
            ctx->flow_params.alpha * ctx->mean +
            (1.0 - ctx->flow_params.alpha) * value;
        ctx->cumulative_sum += value - ctx->mean - ctx->flow_params.delta;

        if (ctx->cumulative_sum < ctx->min_cumulative_sum)
            ctx->min_cumulative_sum = ctx->cumulative_sum;

        int drift_detected = 0;
        if (ctx->row_count > ctx->flow_params.min_instances &&
            (ctx->cumulative_sum - ctx->min_cumulative_sum) >
                ctx->flow_params.threshold) {

            drift_detected = 1;
            ctx->drift_points++;

            ctx->cumulative_sum     = 0.0;
            ctx->min_cumulative_sum = 0.0;
            ctx->mean               = 0.0;
        }

        result.prediction    = drift_detected ? 1 : 0;
        result.actual        = actual_attack;
        result.anomaly_score = (float)value;

        if (ctx->row_count <= ctx->flow_params.debug_rows) {
            printf("\nROW %d\n", ctx->row_count);
            printf("Score %.4f\n", value);
            printf("Actual %s\n", actual_attack ? "ATTACK" : "BENIGN");
            printf("Prediction %s\n",
                   drift_detected ? "ATTACK" : "BENIGN");
        }

    } else { /* MODE_TS */
        if (column_count <= PH_TS_COL_LABEL)
            return result;

        double orig_ip_bytes = 0.0;
        double orig_pkts     = 0.0;
        double resp_pkts     = 0.0;

        orig_ip_bytes = atof(columns[PH_TS_COL_ORIG_IP_BYTES]);
        orig_pkts     = atof(columns[PH_TS_COL_ORIG_PKTS]);
        resp_pkts     = atof(columns[PH_TS_COL_RESP_PKTS]);

        double n1 = log(1.0 + orig_ip_bytes);
        double n2 = log(1.0 + orig_pkts);
        double n3 = log(1.0 + resp_pkts);

        double traffic_score =
            0.45 * n1 +
            0.25 * n2 +
            0.20 * n3 +
            0.10 * fabs(n2 - n3);

        if (isinf(traffic_score) || isnan(traffic_score))
            return result;

        ctx->mean =
            ctx->ts_params.alpha * ctx->mean +
            (1.0 - ctx->ts_params.alpha) * traffic_score;
        ctx->cumulative_sum += traffic_score - ctx->mean - ctx->ts_params.delta;

        if (ctx->cumulative_sum < ctx->min_cumulative_sum)
            ctx->min_cumulative_sum = ctx->cumulative_sum;

        int    drift_detected           = 0;
        double reset_cumulative_sum     = 0.0;
        double reset_min_cumulative_sum = 0.0;

        if (ctx->row_count > ctx->ts_params.min_instances &&
            (ctx->cumulative_sum - ctx->min_cumulative_sum) >
                ctx->ts_params.threshold) {

            drift_detected           = 1;
            ctx->drift_points++;
            ctx->remaining_attack_window = ctx->ts_params.attack_window;

            reset_cumulative_sum     = 0.0;
            reset_min_cumulative_sum = 0.0;
        }

        if (drift_detected) {
            ctx->cumulative_sum     = reset_cumulative_sum;
            ctx->min_cumulative_sum = reset_min_cumulative_sum;
            ctx->mean               = 0.0;
        }

        int predicted_attack = 0;
        if (ctx->remaining_attack_window > 0) {
            predicted_attack = 1;
            ctx->remaining_attack_window--;
        }

        const char *label = columns[PH_TS_COL_LABEL];
        int actual_attack = strstr(label, "Benign") == NULL;

        result.prediction    = predicted_attack;
        result.actual        = actual_attack;
        result.anomaly_score = (float)traffic_score;

        if (ctx->row_count <= ctx->ts_params.debug_rows) {
            printf("[PH SIMPLE] Row=%d score=%.4f actual=%d predicted=%d drift=%d\n",
                   ctx->row_count, traffic_score,
                   actual_attack, predicted_attack, drift_detected);
        }
    }

    return result;
}

size_t page_hinkley_model_bytes(void *ctx)
{
    (void)ctx;
    return sizeof(PageHinkleyCtx);
}

void page_hinkley_destroy(void *ctx)
{
    if (ctx)
        free(ctx);
}

void *ph_interface_init(const AlgorithmConfig *config, schema_t schema) {
    (void)config;
    RunMode mode = (schema == SCHEMA_TIMESERIES) ? MODE_TS : MODE_FLOW;
    return page_hinkley_init(NULL, mode);
}

void ph_interface_train(void *state, const Sample *samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        char temp[1024];
        strncpy(temp, samples[i].raw_csv_line, sizeof(temp) - 1);
        temp[sizeof(temp)-1] = '\0';
        
        char columns[MAX_COLS][MAX_COL_LEN];
        char *ptr = temp;
        int column = 0;
        while (*ptr && column < MAX_COLS) {
            char *start = ptr;
            while (*ptr && *ptr != ',' && *ptr != '\n') ptr++;
            if (*ptr) {
                *ptr = '\0';
                ptr++;
            }
            strncpy(columns[column], start, MAX_COL_LEN - 1);
            columns[column][MAX_COL_LEN - 1] = '\0';
            column++;
        }
        
        page_hinkley_update(state, columns, column);
    }
}

Prediction ph_interface_predict(void *state, const Sample *sample) {
    Prediction p = {0, 0.0f};
    char temp[1024];
    strncpy(temp, sample->raw_csv_line, sizeof(temp) - 1);
    temp[sizeof(temp)-1] = '\0';
    
    char columns[MAX_COLS][MAX_COL_LEN];
    char *ptr = temp;
    int column = 0;
    while (*ptr && column < MAX_COLS) {
        char *start = ptr;
        while (*ptr && *ptr != ',' && *ptr != '\n') ptr++;
        if (*ptr) {
            *ptr = '\0';
            ptr++;
        }
        strncpy(columns[column], start, MAX_COL_LEN - 1);
        columns[column][MAX_COL_LEN - 1] = '\0';
        column++;
    }
    
    AlgoResult res = page_hinkley_update(state, columns, column);
    p.score = res.anomaly_score;
    p.y_pred = res.prediction;
    return p;
}

void ph_interface_cleanup(void *state) {
    page_hinkley_destroy(state);
}

const algo_interface_t page_hinkley_interface = {
    .name = "Page-Hinkley",
    .init = ph_interface_init,
    .train = ph_interface_train,
    .predict = ph_interface_predict,
    .cleanup = ph_interface_cleanup
};