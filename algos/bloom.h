/******************************************************************************
 * File: bloom.h
 *
 * Purpose:
 * Header file for the Bloom Filter anomaly detection plugin.
 * Implements a probabilistic data structure for membership testing to identify
 * unseen (and therefore potentially anomalous) network flows or time-series
 * events based on constructed categorical signatures.
 ******************************************************************************/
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

/*=========================================================
                Bloom Filter Defaults and Macros
=========================================================*/

// Default bit array size for flow schemas.
#define BLOOM_FLOW_DEFAULT_SIZE   2000000

// Default bit array size for time-series schemas.
#define BLOOM_TS_DEFAULT_SIZE      100000

// Default window size for resetting the filter (concept drift adaptation).
#define BLOOM_DEFAULT_WINDOW        1000

// Default number of initial rows considered "safe" for training.
#define BLOOM_DEFAULT_TRAIN_LIMIT  10000

// Number of rows to output debug information.
#define BLOOM_DEFAULT_DEBUG_ROWS        6

// Maximum length of a generated string signature.
#define BLOOM_DEFAULT_SIGNATURE_LEN   512

// Maximum length of a parsed label string.
#define BLOOM_DEFAULT_LABEL_BUF        128

// Number of independent hash functions to use.
#define BLOOM_NUM_HASHES               2

/*=========================================================
                Hash Function Declarations
=========================================================*/

/*
 * bloom_hash_djb2()
 *   Computes the djb2 hash of a string.
 */
unsigned long bloom_hash_djb2(const char *str);

/*
 * bloom_hash_sdbm()
 *   Computes the sdbm hash of a string.
 */
unsigned long bloom_hash_sdbm(const char *str);

/*
 * bloom_hash_fnv1a()
 *   Computes the FNV-1a hash of a string.
 */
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

/*=========================================================
                Bloom Filter Data Structures
=========================================================*/

/*
 * BloomFilter
 *
 * Core data structure representing the probabilistic membership filter.
 *
 * Members:
 *   bit_array - Pointer to the dynamically allocated block of memory.
 *   bit_size  - Total number of bits in the filter.
 *   byte_size - Total number of bytes allocated ((bit_size + 7) / 8).
 */
typedef struct {
    unsigned char *bit_array;
    size_t bit_size;
    size_t byte_size;
} BloomFilter;

/*=========================================================
                Algorithm Configurations
=========================================================*/

/*
 * BloomParams
 *
 * Configuration parameters for the Bloom Filter.
 *
 * Hyperparameters:
 *   bloom_size        - Number of bits in the filter. Increasing reduces false positives
 *                       but uses more memory.
 *   window_size       - Number of rows before the filter is cleared to adapt to drift.
 *                       Increasing improves long-term memory but risks saturation (more false pos).
 *   train_limit       - Number of rows used to populate the filter before predicting.
 *   bytes_threshold   - Discretization boundary for bytes/sec.
 *   packets_threshold - Discretization boundary for packets/sec.
 *   iat_threshold     - Discretization boundary for inter-arrival time.
 *   duration_long     - Discretization boundary for long flows.
 *   duration_medium   - Discretization boundary for medium flows.
 *   packet_large      - Discretization boundary for large packets.
 *   packet_medium     - Discretization boundary for medium packets.
 */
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

/*=========================================================
                Plugin Context
=========================================================*/

/*
 * BloomCtx
 *
 * Internal plugin state maintained across the lifecycle of the algorithm.
 *
 * Members:
 *   mode              - Mode of operation (flow vs time-series).
 *   params            - Currently active hyperparameters.
 *   bf                - The internal BloomFilter instance.
 *   total_rows        - Counter for all ingested rows.
 *   test_rows         - Counter for tested rows.
 *   last_score_bits   - Used for computing the continuous anomaly score.
 *   recent_false_hits - Tracks collisions for debug purposes.
 *   last_signature    - Caches the last computed string signature.
 *   last_label        - Caches the last parsed label.
 */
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