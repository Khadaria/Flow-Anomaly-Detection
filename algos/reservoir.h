#ifndef RESERVOIR_H
#define RESERVOIR_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#define RESERVOIR_MAX_SIZE 1000

typedef struct {
    int k; // size of reservoir per feature
    
    double reservoirs[MAX_FEATURES][RESERVOIR_MAX_SIZE];
    int res_len[MAX_FEATURES];
    long count_seen[MAX_FEATURES];
    
    double run_sum[MAX_FEATURES];
    double run_sumsq[MAX_FEATURES];
} reservoir_model_t;

extern const algo_interface_t reservoir_algo;

#endif
