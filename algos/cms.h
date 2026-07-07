#ifndef ALGO_CMS_H
#define ALGO_CMS_H

#include "algo_interface.h"
#include <stdint.h>

/* Sketch dimensions and thresholds */
#define CMS_DEFAULT_WIDTH      2000
#define CMS_DEFAULT_DEPTH      5
#define CMS_DEFAULT_THRESHOLD   0.02
#define CMS_DEFAULT_WINDOW      2500
#define CMS_MAX_DEPTH           16

/* FNV-1a hashing constants */
#define CMS_MAX_KEY_LEN         256
#define CMS_FNV_PRIME_32        0x01000193u
#define CMS_FNV_OFFSET_32       0x811c9dc5u

typedef struct {
    uint64_t *table;             /* hash table [depth][width] */
    int width;                   /* columns per row */
    int depth;                   /* number of rows */
    double threshold_fraction;   /* heavy-hitter threshold */
    int window_size;             /* sliding window size */
    uint64_t total;              /* observations since reset */
    uint32_t seeds[CMS_MAX_DEPTH];  /* hash seeds */
    float last_score;            /* cached frequency fraction */
} cms_model_t;

extern const algo_interface_t cms_algo;

#endif /* ALGO_CMS_H */
