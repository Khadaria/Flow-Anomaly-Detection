/******************************************************************************
 * File: cusum.h
 *
 * Purpose:
 * Header file for the Cumulative Sum (CUSUM) algorithm.
 * CUSUM is a sequential analysis technique used to detect shifts in the 
 * mean of a streaming signal. In this context, it monitors the z-score of 
 * incoming feature vectors to detect sudden spikes or drops indicating anomalies.
 ******************************************************************************/
#ifndef CUSUM_H
#define CUSUM_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

/*=========================================================
                Macros and Constants
=========================================================*/

// Minimum number of samples required before starting to accumulate CUSUM values.
#define CUSUM_WARMUP_SAMPLES   30

// Alpha factor for the Exponential Moving Average (EMA) used to update the mean.
#define CUSUM_EMA_ALPHA        0.005

// (Unused) Threshold ratio for soft-resetting the accumulator.
#define CUSUM_SOFT_RESET       0.5

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * cusum_model_t
 *
 * State structure for the CUSUM algorithm.
 *
 * Members:
 *   threshold - The control limit (h); if a sum exceeds this, an anomaly is flagged.
 *   drift     - The allowable slack (k); deviations smaller than this are ignored.
 *   pos_sum   - Cumulative sum for positive deviations (increases in mean).
 *   neg_sum   - Cumulative sum for negative deviations (decreases in mean).
 *   mu        - Running mean of the data stream.
 *   M2        - Sum of squares of differences from the current mean (Welford's algorithm).
 *   n         - Number of samples processed.
 */

typedef struct {
    double threshold;
    double drift;
    double pos_sum;
    double neg_sum;
    double mu;
    double M2;
    long   n;
} cusum_model_t;

/*
 * cusum_algo
 *
 * Exported interface object registering the CUSUM algorithm.
 */
extern const algo_interface_t cusum_algo;

#endif
