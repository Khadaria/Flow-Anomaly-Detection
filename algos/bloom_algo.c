/******************************************************************************
 * File: bloom_algo.c
 *
 * Purpose:
 * Implements the Bloom Filter algorithm plugin.
 * Handles configuration, signature construction (extracting specific
 * categorical features from raw CSV strings), hash-based membership 
 * testing, and framework compliance via the algo_interface_t struct.
 *
 * It generates discrete features (LOW/MEDIUM/HIGH) from continuous 
 * flow features to build stable strings that can be hashed and added 
 * to the Bloom filter.
 ******************************************************************************/


#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "bloom.h"
#include "../benchmark/benchmark.h"

/* ================================================================
 * Internal helpers
 * ================================================================ */


/*
 * bloom_write_last_label()
 *   Copy a label string safely into the context for debugging / scoring.
 */
static void bloom_write_last_label(BloomCtx *ctx, const char *label)
{
    if (!ctx) return;
    if (!label) label = "";

    strncpy(ctx->last_label, label, BLOOM_DEFAULT_LABEL_BUF - 1);
    ctx->last_label[BLOOM_DEFAULT_LABEL_BUF - 1] = '\0';
}


/*
 * bloom_write_last_signature()
 *   Copy a signature string safely into the context for debug / scoring.
 */
static void bloom_write_last_signature(BloomCtx *ctx, const char *sig)
{
    if (!ctx) return;
    if (!sig) sig = "";

    strncpy(ctx->last_signature, sig, BLOOM_DEFAULT_SIGNATURE_LEN - 1);
    ctx->last_signature[BLOOM_DEFAULT_SIGNATURE_LEN - 1] = '\0';
}


/*
 * bloom_composite_score()
 *   Return a simple score based on how many of the hash positions are set.
 *   This keeps anomaly_score threshold-free while preserving Bloom behavior.
 *   UPDATED: use three hashes (djb2, sdbm, fnv1a) and average over 3 bits.
 */
static float bloom_composite_score(const BloomFilter *bf, const char *item)
{
    unsigned long h1 = bloom_hash_djb2(item);
    unsigned long h2 = bloom_hash_sdbm(item);
    unsigned long h3 = bloom_hash_fnv1a(item);

    int b1 = bloom_get_bit(bf, bloom_index(h1, bf->bit_size));
    int b2 = bloom_get_bit(bf, bloom_index(h2, bf->bit_size));
    int b3 = bloom_get_bit(bf, bloom_index(h3, bf->bit_size));

    return (float)(b1 + b2 + b3) / 3.0f;
}


/*
 * bloom_train_should_add()
 *   Decide whether the current row belongs to the training phase.
 */
static int bloom_train_should_add(const BloomCtx *ctx)
{
    return ctx->total_rows <= ctx->params.train_limit;
}


/* ================================================================
 * Parameter helpers
 * ================================================================ */


BloomParams bloom_get_default_params(RunMode mode)
{
    BloomParams p;

    if (mode == MODE_FLOW) {
        p.bloom_size     = BLOOM_FLOW_DEFAULT_SIZE;
        p.window_size    = 0;
        p.train_limit    = BLOOM_DEFAULT_TRAIN_LIMIT;
        p.debug_rows     = BLOOM_DEFAULT_DEBUG_ROWS;

        p.bytes_threshold   = 50000.0;
        p.packets_threshold = 2000.0;
        p.iat_threshold     = 80000.0;
        p.duration_long     = 500000.0;
        p.duration_medium   = 000.0;
        p.packet_large      = 1000.0;
        p.packet_medium     = 200.0;
    } else {
        p.bloom_size     = BLOOM_TS_DEFAULT_SIZE;
        p.window_size    = BLOOM_DEFAULT_WINDOW;
        p.train_limit    = 0;
        p.debug_rows     = BLOOM_DEFAULT_DEBUG_ROWS;

        p.bytes_threshold   = 0.0;
        p.packets_threshold = 0.0;
        p.iat_threshold     = 0.0;
        p.duration_long     = 0.0;
        p.duration_medium   = 0.0;
        p.packet_large      = 0.0;
        p.packet_medium     = 0.0;
    }

    return p;
}


int bloom_validate_int(int *value, int min, int max, int default_val)
{
    if (*value < min || *value > max) {
        printf("Warning: Value %d out of range [%d-%d], using default: %d\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}


double bloom_validate_double(double *value, double min, double max, double default_val)
{
    if (*value < min || *value > max || isnan(*value) || isinf(*value)) {
        printf("Warning: Value %.2f out of range [%.2f-%.2f], using default: %.2f\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}


/* Optional interactive parameter input (you can keep or skip this for CLI-only) */
BloomParams bloom_get_user_params(RunMode mode)
{
    BloomParams params = bloom_get_default_params(mode);

    printf("\n==================================\n");
    printf("BLOOM FILTER PARAMETER INPUT\n");
    printf("Mode: %s\n", mode == MODE_FLOW ? "FLOW" : "TIME SERIES");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Bloom Filter Size (range: 10000-10000000, default: %d):\n", params.bloom_size);
    printf("> ");
    if (scanf("%d", &params.bloom_size) != 1)
        params.bloom_size = bloom_get_default_params(mode).bloom_size;
    bloom_validate_int(&params.bloom_size, 10000, 10000000,
                       bloom_get_default_params(mode).bloom_size);

    if (mode == MODE_FLOW) {
        printf("\nTraining Row Limit (range: 1000-500000, default: %d):\n", params.train_limit);
        printf("> ");
        if (scanf("%d", &params.train_limit) != 1)
            params.train_limit = bloom_get_default_params(mode).train_limit;
        bloom_validate_int(&params.train_limit, 1000, 500000,
                           bloom_get_default_params(mode).train_limit);

        printf("\nBytes/sec Threshold for HIGH (default: %.0f):\n", params.bytes_threshold);
        printf("> ");
        if (scanf("%lf", &params.bytes_threshold) != 1)
            params.bytes_threshold = bloom_get_default_params(mode).bytes_threshold;
        bloom_validate_double(&params.bytes_threshold, 1000, 1000000,
                              bloom_get_default_params(mode).bytes_threshold);

        printf("\nPackets/sec Threshold for HIGH (default: %.0f):\n", params.packets_threshold);
        printf("> ");
        if (scanf("%lf", &params.packets_threshold) != 1)
            params.packets_threshold = bloom_get_default_params(mode).packets_threshold;
        bloom_validate_double(&params.packets_threshold, 100, 10000,
                              bloom_get_default_params(mode).packets_threshold);

        printf("\nIAT Mean Threshold for HIGH (default: %.0f):\n", params.iat_threshold);
        printf("> ");
        if (scanf("%lf", &params.iat_threshold) != 1)
            params.iat_threshold = bloom_get_default_params(mode).iat_threshold;
        bloom_validate_double(&params.iat_threshold, 1000, 1000000,
                              bloom_get_default_params(mode).iat_threshold);

        printf("\nDuration LONG Threshold (default: %.0f):\n", params.duration_long);
        printf("> ");
        if (scanf("%lf", &params.duration_long) != 1)
            params.duration_long = bloom_get_default_params(mode).duration_long;
        bloom_validate_double(&params.duration_long, 100000, 10000000,
                              bloom_get_default_params(mode).duration_long);

        printf("\nDuration MEDIUM Threshold (default: %.0f):\n", params.duration_medium);
        printf("> ");
        if (scanf("%lf", &params.duration_medium) != 1)
            params.duration_medium = bloom_get_default_params(mode).duration_medium;
        bloom_validate_double(&params.duration_medium, 1000, 100000,
                              bloom_get_default_params(mode).duration_medium);

        printf("\nPacket Size LARGE Threshold (default: %.0f):\n", params.packet_large);
        printf("> ");
        if (scanf("%lf", &params.packet_large) != 1)
            params.packet_large = bloom_get_default_params(mode).packet_large;
        bloom_validate_double(&params.packet_large, 500, 2000,
                              bloom_get_default_params(mode).packet_large);

        printf("\nPacket Size MEDIUM Threshold (default: %.0f):\n", params.packet_medium);
        printf("> ");
        if (scanf("%lf", &params.packet_medium) != 1)
            params.packet_medium = bloom_get_default_params(mode).packet_medium;
        bloom_validate_double(&params.packet_medium, 100, 500,
                              bloom_get_default_params(mode).packet_medium);
    } else {
        printf("\nWindow Size (rows before reset) (range: 100-10000, default: %d):\n", params.window_size);
        printf("> ");
        if (scanf("%d", &params.window_size) != 1)
            params.window_size = bloom_get_default_params(mode).window_size;
        bloom_validate_int(&params.window_size, 100, 10000,
                           bloom_get_default_params(mode).window_size);
    }

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Bloom Size: %d\n", params.bloom_size);
    printf("Debug Rows: %d\n", params.debug_rows);
    if (mode == MODE_FLOW) {
        printf("Training Limit: %d\n", params.train_limit);
        printf("Bytes Threshold: %.0f\n", params.bytes_threshold);
        printf("Packets Threshold: %.0f\n", params.packets_threshold);
        printf("IAT Threshold: %.0f\n", params.iat_threshold);
        printf("Duration LONG: %.0f, MEDIUM: %.0f\n",
               params.duration_long, params.duration_medium);
        printf("Packet Size LARGE: %.0f, MEDIUM: %.0f\n",
               params.packet_large, params.packet_medium);
    } else {
        printf("Window Size: %d\n", params.window_size);
    }
    printf("==================================\n\n");

    return params;
}


/* ================================================================
 * Bloom filter primitives
 * ================================================================ */


unsigned long bloom_hash_djb2(const char *str)
{
    unsigned long hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + (unsigned long)c;
    return hash;
}


unsigned long bloom_hash_sdbm(const char *str)
{
    unsigned long hash = 0;
    int c;
    while ((c = *str++))
        hash = (unsigned long)c + (hash << 6) + (hash << 16) - hash;
    return hash;
}


/* NEW: third hash function fnv1a, as in original flow Bloom */
unsigned long bloom_hash_fnv1a(const char *str)
{
    unsigned long hash = 2166136261u;
    int c;

    while ((c = *str++)) {
        hash ^= (unsigned long)(unsigned char)c;
        hash *= 16777619u;
    }

    return hash;
}


size_t bloom_index(unsigned long h, size_t bit_size)
{
    return (size_t)(h % bit_size);
}


void bloom_set_bit(BloomFilter *bf, size_t idx)
{
    bf->bit_array[idx / 8] |= (unsigned char)(1u << (idx % 8));
}


int bloom_get_bit(const BloomFilter *bf, size_t idx)
{
    return (bf->bit_array[idx / 8] & (unsigned char)(1u << (idx % 8))) != 0;
}


int bloom_filter_init(BloomFilter *bf, int bit_size)
{
    if (!bf || bit_size <= 0)
        return 0;

    bf->bit_size  = (size_t)bit_size;
    bf->byte_size = (bf->bit_size + 7) / 8;
    bf->bit_array = (unsigned char *)track_calloc(bf->byte_size, sizeof(unsigned char));
    return bf->bit_array != NULL;
}


/* UPDATED: use three hashes djb2, sdbm, fnv1a in bloom_add */
void bloom_add(BloomFilter *bf, const char *item)
{
    unsigned long h1 = bloom_hash_djb2(item);
    unsigned long h2 = bloom_hash_sdbm(item);
    unsigned long h3 = bloom_hash_fnv1a(item);

    bloom_set_bit(bf, bloom_index(h1, bf->bit_size));
    bloom_set_bit(bf, bloom_index(h2, bf->bit_size));
    bloom_set_bit(bf, bloom_index(h3, bf->bit_size));
}


/* UPDATED: check all three bits in bloom_check */
int bloom_check(const BloomFilter *bf, const char *item)
{
    unsigned long h1 = bloom_hash_djb2(item);
    unsigned long h2 = bloom_hash_sdbm(item);
    unsigned long h3 = bloom_hash_fnv1a(item);

    int bit1 = bloom_get_bit(bf, bloom_index(h1, bf->bit_size));
    if (!bit1) return 0;

    int bit2 = bloom_get_bit(bf, bloom_index(h2, bf->bit_size));
    if (!bit2) return 0;

    int bit3 = bloom_get_bit(bf, bloom_index(h3, bf->bit_size));
    if (!bit3) return 0;

    return 1;
}


void bloom_filter_free(BloomFilter *bf)
{
    if (!bf) return;

    track_free(bf->bit_array, bf->byte_size * sizeof(unsigned char));
    bf->bit_array = NULL;
    bf->bit_size  = 0;
    bf->byte_size = 0;
}


/* ================================================================
 * CSV helpers and signature builders
 * ================================================================ */


int bloom_parse_row(char *line, char columns[MAX_COLS][MAX_COL_LEN], int max_cols)
{
    char *token;
    int column = 0;

    token = strtok(line, ",");
    while (token != NULL && column < max_cols) {
        strncpy(columns[column], token, MAX_COL_LEN - 1);
        columns[column][MAX_COL_LEN - 1] = '\0';
        token = strtok(NULL, ",");
        column++;
    }

    return column;
}


int bloom_is_attack_label(const char *label)
{
    if (!label) return 0;
    return strstr(label, "BENIGN") == NULL &&
           strstr(label, "Benign") == NULL;
}


/* OLD high/low helper remains for bytes/packets/iat */
void bloom_classify_high_low(double value, double threshold, char *category)
{
    if (value > threshold)
        strcpy(category, "HIGH");
    else
        strcpy(category, "LOW");
}


void bloom_classify_duration(double value, double long_th, double medium_th, char *category)
{
    if (value > long_th)
        strcpy(category, "LONG");
    else if (value > medium_th)
        strcpy(category, "MEDIUM");
    else
        strcpy(category, "SHORT");
}


/* NEW: packet classification SMALL/MEDIUM/LARGE to match original flow code */
void bloom_classify_packet(double value, double large_th, double medium_th, char *category)
{
    if (value > large_th)
        strcpy(category, "LARGE");
    else if (value > medium_th)
        strcpy(category, "MEDIUM");
    else
        strcpy(category, "SMALL");
}


void bloom_build_flow_signature(
    const char *dest_port,
    const char *duration_category,
    const char *bytes_category,
    const char *packets_category,
    const char *syn_flag,
    const char *ack_flag,
    const char *iat_category,
    const char *packet_category,
    char *signature,
    size_t signature_len)
{
    snprintf(signature, signature_len, "%s_%s_%s_%s_%s_%s_%s_%s",
             dest_port,
             duration_category,
             bytes_category,
             packets_category,
             syn_flag,
             ack_flag,
             iat_category,
             packet_category);
}


void bloom_build_ts_signature(
    const char *resp_port,
    const char *proto,
    const char *conn_state,
    const char *orig_pkts,
    const char *resp_pkts,
    char *signature,
    size_t signature_len)
{
    snprintf(signature, signature_len, "%s_%s_%s_%s_%s",
             resp_port,
             proto,
             conn_state,
             orig_pkts,
             resp_pkts);
}


/* ================================================================
 * Framework-facing plugin functions
 * ================================================================ */


void *bloom_init(const ParamList *params, RunMode mode)
{
    BloomCtx *ctx = (BloomCtx *)track_calloc(1, sizeof(BloomCtx));
    if (!ctx)
        return NULL;

    ctx->mode   = mode;
    ctx->params = bloom_get_default_params(mode);

    if (mode == MODE_FLOW) {
        ctx->params.bloom_size        = (int)param_get(params, "bloom_size", (double)ctx->params.bloom_size);
        ctx->params.train_limit       = (int)param_get(params, "train_limit", (double)ctx->params.train_limit);
        ctx->params.bytes_threshold   = param_get(params, "bytes_threshold", ctx->params.bytes_threshold);
        ctx->params.packets_threshold = param_get(params, "packets_threshold", ctx->params.packets_threshold);
        ctx->params.iat_threshold     = param_get(params, "iat_threshold", ctx->params.iat_threshold);
        ctx->params.duration_long     = param_get(params, "duration_long", ctx->params.duration_long);
        ctx->params.duration_medium   = param_get(params, "duration_medium", ctx->params.duration_medium);
        ctx->params.packet_large      = param_get(params, "packet_large", ctx->params.packet_large);
        ctx->params.packet_medium     = param_get(params, "packet_medium", ctx->params.packet_medium);
        ctx->params.debug_rows        = (int)param_get(params, "debug_rows", (double)ctx->params.debug_rows);
    } else {
        ctx->params.bloom_size   = (int)param_get(params, "bloom_size", (double)ctx->params.bloom_size);
        ctx->params.window_size  = (int)param_get(params, "window_size", (double)ctx->params.window_size);
        ctx->params.debug_rows   = (int)param_get(params, "debug_rows", (double)ctx->params.debug_rows);
    }

    if (!bloom_filter_init(&ctx->bf, ctx->params.bloom_size)) {
        track_free(ctx, sizeof(BloomCtx));
        return NULL;
    }

    ctx->total_rows = 0;

    return ctx;
}


AlgoResult bloom_update(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count)
{
   AlgoResult result = {
    .prediction = 0,
    .actual = 0,
    .anomaly_score = 0.0
};
    BloomCtx  *ctx    = (BloomCtx *)ctxp;

    if (!ctx || column_count <= 0)
        return result;

    ctx->total_rows++;

    char signature[BLOOM_DEFAULT_SIGNATURE_LEN] = {0};
    int  actual            = 0;
    int  predicted_attack  = 0;

    if (ctx->mode == MODE_FLOW) {
        if (column_count <= BLOOM_FLOW_COL_LABEL)
            return result;

        const char *dest_port = columns[BLOOM_FLOW_COL_DEST_PORT];
        const char *duration  = columns[BLOOM_FLOW_COL_DURATION];
        const char *bytes_sec = columns[BLOOM_FLOW_COL_BYTES_SEC];
        const char *pkts_sec  = columns[BLOOM_FLOW_COL_PACKETS_SEC];
        const char *iat_mean  = columns[BLOOM_FLOW_COL_IAT_MEAN];
        const char *pkt_mean  = columns[BLOOM_FLOW_COL_PKT_LEN_MEAN];
        const char *syn_flag  = columns[BLOOM_FLOW_COL_SYN_FLAG];
        const char *ack_flag  = columns[BLOOM_FLOW_COL_ACK_FLAG];
        const char *label     = columns[BLOOM_FLOW_COL_LABEL];

        double bytes = atof(bytes_sec);
        double pkts  = atof(pkts_sec);
        double iat   = atof(iat_mean);
        double pkt   = atof(pkt_mean);
        double dur   = atof(duration);

        char bytes_cat[16], pkts_cat[16], iat_cat[16], dur_cat[16], pkt_cat[16];

        bloom_classify_high_low(bytes, ctx->params.bytes_threshold,   bytes_cat);
        bloom_classify_high_low(pkts,  ctx->params.packets_threshold, pkts_cat);
        bloom_classify_high_low(iat,   ctx->params.iat_threshold,     iat_cat);
        bloom_classify_duration(dur,   ctx->params.duration_long,
                                ctx->params.duration_medium,         dur_cat);
        /* UPDATED: packet length categorization SMALL/MEDIUM/LARGE */
        bloom_classify_packet(pkt,
                              ctx->params.packet_large,
                              ctx->params.packet_medium,
                              pkt_cat);

        bloom_build_flow_signature(dest_port, dur_cat, bytes_cat, pkts_cat,
                                  syn_flag, ack_flag, iat_cat, pkt_cat,
                                  signature, sizeof(signature));

        bloom_write_last_signature(ctx, signature);
        bloom_write_last_label(ctx, label);

        actual = bloom_is_attack_label(label);

        if (bloom_train_should_add(ctx)) {
            /* Training phase: learn attack signatures, but skip metrics */
            if (actual)
                bloom_add(&ctx->bf, signature);

            result.actual        = -1;   /* framework.c will skip this row */
            result.prediction    = 0;
            result.anomaly_score = 0.0f;
            return result;
        } else {
            /* Testing phase: reproduce original flow logic
             * Original: predicted_attack = bloom_check(&bf, signature);
             * No negation.
             */
            predicted_attack = bloom_check(&ctx->bf, signature);
            bloom_add(&ctx->bf, signature);
        }
    } else {
        if (column_count <= BLOOM_TS_COL_LABEL)
            return result;

        const char *resp_p    = columns[BLOOM_TS_COL_RESP_PORT];
        const char *proto     = columns[BLOOM_TS_COL_PROTO];
        const char *conn      = columns[BLOOM_TS_COL_CONN_STATE];
        const char *orig_pkts = columns[BLOOM_TS_COL_ORIG_PKTS];
        const char *resp_pkts = columns[BLOOM_TS_COL_RESP_PKTS];
        const char *label     = columns[BLOOM_TS_COL_LABEL];

        bloom_build_ts_signature(resp_p, proto, conn, orig_pkts, resp_pkts,
                                 signature, sizeof(signature));

        bloom_write_last_signature(ctx, signature);
        bloom_write_last_label(ctx, label);

        actual = bloom_is_attack_label(label);

        /* Window reset kept exactly as in your time-series implementation */
        if (ctx->params.window_size > 0 &&
            (ctx->total_rows % ctx->params.window_size) == 0) {
            bloom_filter_free(&ctx->bf);
            bloom_filter_init(&ctx->bf, ctx->params.bloom_size);
        }

        /* 
         * Time-series prediction logic:
         * If the signature is present in the bloom filter, it's normal (benign).
         * If absent (!bloom_check), it's anomalous (attack). 
         */
        predicted_attack = !bloom_check(&ctx->bf, signature);
        bloom_add(&ctx->bf, signature);
    }

    result.prediction    = predicted_attack;
    result.actual        = actual;
    result.anomaly_score = bloom_composite_score(&ctx->bf, signature);

    if (ctx->total_rows <= ctx->params.debug_rows) {
        printf("\n[BLOOM ROW %ld]\n", ctx->total_rows);
        printf("Signature : %s\n", signature);
        printf("Actual    : %s\n", actual ? "ATTACK" : "BENIGN");
        printf("Prediction: %s\n", predicted_attack ? "ATTACK" : "BENIGN");
        printf("Score     : %.3f\n", result.anomaly_score);
    }

    return result;
}


size_t bloom_model_bytes(void *ctxp)
{
    BloomCtx *ctx = (BloomCtx *)ctxp;
    if (!ctx)
        return 0;

    return sizeof(BloomCtx) + ctx->bf.byte_size;
}


void bloom_destroy(void *ctxp)
{
    BloomCtx *ctx = (BloomCtx *)ctxp;
    if (!ctx)
        return;

    bloom_filter_free(&ctx->bf);
    track_free(ctx, sizeof(BloomCtx));
}


/*=========================================================
                Framework Interface Mappings
=========================================================*/

void *bloom_interface_init(const AlgorithmConfig *config, schema_t schema) {
    (void)config;
    RunMode mode = (schema == SCHEMA_TIMESERIES) ? MODE_TS : MODE_FLOW;
    return bloom_init(NULL, mode);
}

void bloom_interface_train(void *state, const Sample *samples, size_t count) {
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
        
        bloom_update(state, columns, column);
    }
}

Prediction bloom_interface_predict(void *state, const Sample *sample) {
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
    
    AlgoResult res = bloom_update(state, columns, column);
    p.score = res.anomaly_score;
    p.y_pred = res.prediction;
    return p;
}

void bloom_interface_cleanup(void *state) {
    bloom_destroy(state);
}

const algo_interface_t bloom_interface = {
    .name = "Bloom Filter",
    .init = bloom_interface_init,
    .train = bloom_interface_train,
    .predict = bloom_interface_predict,
    .cleanup = bloom_interface_cleanup
};
