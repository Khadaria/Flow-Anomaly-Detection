/******************************************************************************
 * File: ewma.h
 *
 * Purpose:
 * Header file for the Exponentially Weighted Moving Average (EWMA) algorithm.
 * EWMA is a statistical technique for tracking the continuous moving average
 * and variance of a data stream, assigning exponentially decreasing weights 
 * to older observations. It identifies anomalies when a new sample deviates
 * significantly from the expected mean.
 ******************************************************************************/
#ifndef ALGO_EWMA_H
#define ALGO_EWMA_H

#include "algo_interface.h"

/*=========================================================
                Macros and Constants
=========================================================*/

// Default smoothing factor (alpha). Higher = reacts faster to recent changes.
#define EWMA_DEFAULT_ALPHA  0.05

// Default z-score threshold (k) for triggering an alarm.
#define EWMA_DEFAULT_K      1.5

// Minimum bound for variance to prevent divide-by-zero during z-score calculation.
#define EWMA_MIN_VAR             1e-6

// Minimum bound for standard deviation.
#define EWMA_MIN_SIGMA           1e-3

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * ewma_model_t
 *
 * Internal state for the EWMA model.
 *
 * Members:
 *   alpha      - Weight of the most recent observation [0, 1].
 *   k          - The control limit (z-score threshold).
 *   mean       - The current exponentially weighted moving average.
 *   variance   - The current exponentially weighted moving variance.
 *   n          - The total number of observations processed.
 *   last_score - The calculated z-score for the most recent sample.
 */
typedef struct {
    double alpha;
    double k;
    double mean;
    double variance;
    long   n;
    float  last_score;
} ewma_model_t;

/*
 * ewma_algo
 *
 * Exported interface object registering the EWMA algorithm.
 */
extern const algo_interface_t ewma_algo;

#endif /* ALGO_EWMA_H */
