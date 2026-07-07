/*
 * bloom.h -- Bloom filter plugin for the shared streaming framework.
 *
 * Description:
 * -----------
 *   This plugin implements a Bloom-filter-based membership detector in the
 *   AlgoOps vtable format used by the shared framework. It supports two
 *   operating modes:
 *     - MODE_FLOW: flow-based signature generation
 *     - MODE_TS:   time-series signature generation
 *
 *   The framework owns CSV parsing, normalization, and metrics. This module
 *   owns only Bloom state, signature construction, and membership checks.
 *
 * Author:
 * -------
 *   VANSHIKA VISHNAWAT
 */
#ifndef BLOOM_H
#define BLOOM_H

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

/* ================================================================
 * Bloom filter defaults
 * ================================================================ */
#define BLOOM_FLOW_DEFAULT_SIZE   2000000
#define BLOOM_TS_DEFAULT_SIZE      100000
#define BLOOM_DEFAULT_WINDOW        1000
#define BLOOM_DEFAULT_TRAIN_LIMIT  10000
#define BLOOM_DEFAULT_DEBUG_ROWS        6
#define BLOOM_DEFAULT_SIGNATURE_LEN   512
#define BLOOM_DEFAULT_LABEL_BUF        128
#define BLOOM_NUM_HASHES               2
/* Hash functions */
unsigned long bloom_hash_djb2(const char *str);
unsigned long bloom_hash_sdbm(const char *str);
unsigned long bloom_hash_fnv1a(const char *str);
/* ================================================================
 * Column indexes for supported datasets
 * ================================================================ */
#define BLOOM_FLOW_COL_DEST_PORT       0
#define BLOOM_FLOW_COL_DURATION        1
#define BLOOM_FLOW_COL_BYTES_SEC      14
#define BLOOM_FLOW_COL_PACKETS_SEC    15
#define BLOOM_FLOW_COL_IAT_MEAN       16
#define BLOOM_FLOW_COL_PKT_LEN_MEAN   40
#define BLOOM_FLOW_COL_SYN_FLAG       45
#define BLOOM_FLOW_COL_ACK_FLAG       48
#define BLOOM_FLOW_COL_LABEL          78

#define BLOOM_TS_COL_RESP_PORT         5
#define BLOOM_TS_COL_PROTO             6
#define BLOOM_TS_COL_CONN_STATE       11
#define BLOOM_TS_COL_ORIG_PKTS        16
#define BLOOM_TS_COL_RESP_PKTS        18
#define BLOOM_TS_COL_LABEL            21

/* ================================================================
 * Bloom filter structure
 * ================================================================ */
typedef struct {
    unsigned char *bit_array;
    size_t bit_size;
    size_t byte_size;
} BloomFilter;

/* ================================================================
 * Runtime parameters
 * ================================================================ */
typedef struct {
    int bloom_size;
    int window_size;
    int train_limit;
    int debug_rows;

    double bytes_threshold;
    double packets_threshold;
    double iat_threshold;
    double duration_long;
    double duration_medium;
    double packet_large;
    double packet_medium;
} BloomParams;

/* ================================================================
 * Plugin context
 * ================================================================ */
typedef struct {
    RunMode mode;
    BloomParams params;
    BloomFilter bf;

    long total_rows;
    long test_rows;
    long last_score_bits;
    int recent_false_hits;
    char last_signature[BLOOM_DEFAULT_SIGNATURE_LEN];
    char last_label[BLOOM_DEFAULT_LABEL_BUF];
} BloomCtx;

/* ================================================================
 * Public parameter helpers
 * ================================================================ */
BloomParams bloom_get_default_params(RunMode mode);
int bloom_validate_int(int *value, int min, int max, int default_val);
double bloom_validate_double(double *value, double min, double max, double default_val);
BloomParams bloom_get_user_params(RunMode mode);

/* ================================================================
 * Bloom filter primitives
 * ================================================================ */
unsigned long bloom_hash_djb2(const char *str);
unsigned long bloom_hash_sdbm(const char *str);
size_t bloom_index(unsigned long h, size_t bit_size);
void bloom_set_bit(BloomFilter *bf, size_t idx);
int bloom_get_bit(const BloomFilter *bf, size_t idx);
int bloom_filter_init(BloomFilter *bf, int bit_size);
void bloom_add(BloomFilter *bf, const char *item);
int bloom_check(const BloomFilter *bf, const char *item);
void bloom_filter_free(BloomFilter *bf);

/* ================================================================
 * CSV helpers and signature builders
 * ================================================================ */
int bloom_parse_row(char *line, char columns[MAX_COLS][MAX_COL_LEN], int max_cols);
int bloom_is_attack_label(const char *label);

void bloom_classify_high_low(double value, double threshold, char *category);
void bloom_classify_duration(double value, double long_th, double medium_th, char *category);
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
    size_t signature_len
);

void bloom_build_ts_signature(
    const char *resp_port,
    const char *proto,
    const char *conn_state,
    const char *orig_pkts,
    const char *resp_pkts,
    char *signature,
    size_t signature_len
);

/* ================================================================
 * Framework-facing helpers
 * ================================================================ */
void *bloom_init(const ParamList *params, RunMode mode);
AlgoResult bloom_update(
    void *ctx,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count);
float bloom_score(void *ctx);
size_t bloom_model_bytes(void *ctx);
void bloom_destroy(void *ctx);


#ifdef __cplusplus
}
#endif
#endif /* BLOOM_H */