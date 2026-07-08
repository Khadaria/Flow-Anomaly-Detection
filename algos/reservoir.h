/******************************************************************************
 * File: reservoir.h
 *
 * Purpose:
 * Header file for the Reservoir Sampling anomaly detection algorithm.
 * Maintains a fixed-size representative sample of a data stream over time 
 * using Algorithm R, enabling statistical analysis over theoretically infinite 
 * streams with bounded memory.
 ******************************************************************************/
#ifndef RESERVOIR_H
#define RESERVOIR_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

/*=========================================================
                Macros and Constants
=========================================================*/

// Maximum size of the reservoir per feature.
#define RESERVOIR_MAX_SIZE 1000

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * reservoir_model_t
 *
 * Internal state for the Reservoir Sampling model.
 *
 * Members:
 *   k          - Configured size of the reservoir per feature.
 *   reservoirs - 2D array holding the sampled values for each feature.
 *   res_len    - Current number of items in the reservoir for each feature.
 *   count_seen - Total number of samples processed per feature.
 *   run_sum    - Running sum of the values currently in the reservoir.
 *   run_sumsq  - Running sum of squares of the values in the reservoir.
 *   threshold  - Anomaly detection threshold.
 */
typedef struct {
    int k; // size of reservoir per feature
    float threshold;
    
    double reservoirs[MAX_FEATURES][RESERVOIR_MAX_SIZE];
    int res_len[MAX_FEATURES];
    long count_seen[MAX_FEATURES];
    
    double run_sum[MAX_FEATURES];
    double run_sumsq[MAX_FEATURES];
} reservoir_model_t;

/*
 * reservoir_algo
 *
 * Exported interface object registering the Reservoir Sampling algorithm.
 */
extern const algo_interface_t reservoir_algo;

#endif
