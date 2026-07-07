#ifndef CUSUM_H
#define CUSUM_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#define CUSUM_WARMUP_SAMPLES   30
#define CUSUM_EMA_ALPHA        0.005
#define CUSUM_SOFT_RESET       0.5

typedef struct {
    double threshold;
    double drift;
    double pos_sum;
    double neg_sum;
    double mu;
    double M2;
    long   n;
} cusum_model_t;

extern const algo_interface_t cusum_algo;

#endif
