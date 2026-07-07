/******************************************************************************
 * File: cms.h
 *
 * Purpose:
 * Header file for the Count-Min Sketch (CMS) algorithm.
 * CMS is a probabilistic data structure used to estimate the frequency of 
 * events in a data stream. In this framework, it identifies "heavy hitters" 
 * (high-frequency signatures) which may indicate volumetric anomalies like 
 * DDoS attacks.
 ******************************************************************************/
#ifndef ALGO_CMS_H
#define ALGO_CMS_H

#include "algo_interface.h"
#include <stdint.h>

/*=========================================================
                Sketch Dimensions and Hyperparameters
=========================================================*/
#define CMS_DEFAULT_WIDTH      2000
#define CMS_DEFAULT_DEPTH      5
#define CMS_DEFAULT_THRESHOLD   0.02
#define CMS_DEFAULT_WINDOW      2500
#define CMS_MAX_DEPTH           16

/*=========================================================
                Hashing Constants
=========================================================*/
#define CMS_MAX_KEY_LEN         256
#define CMS_FNV_PRIME_32        0x01000193u
#define CMS_FNV_OFFSET_32       0x811c9dc5u

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * cms_model_t
 *
 * State structure for the Count-Min Sketch model.
 *
 * Members:
 *   table              - 2D array of counters flattened into a 1D array.
 *   width              - Number of columns (buckets) per hash function.
 *   depth              - Number of independent hash functions (rows).
 *   threshold_fraction - Frequency threshold to flag an item as a heavy hitter.
 *   window_size        - Number of observations before resetting the sketch.
 *   total              - Total number of items observed since the last reset.
 *   seeds              - Array of unique random seeds for the FNV hash.
 *   last_score         - Cached frequency fraction for the last predicted item.
 */
typedef struct {
    uint64_t *table;
    int width;
    int depth;
    double threshold_fraction;
    int window_size;
    uint64_t total;
    uint32_t seeds[CMS_MAX_DEPTH];
    float last_score;
} cms_model_t;

/*
 * cms_algo
 *
 * Exported interface struct to register the CMS algorithm with the framework.
 */
extern const algo_interface_t cms_algo;

#endif /* ALGO_CMS_H */
