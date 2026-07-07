#ifndef ALGO_EWMA_H
#define ALGO_EWMA_H

#include "algo_interface.h"

/* Mode-specific defaults */
#define EWMA_DEFAULT_ALPHA  0.05
#define EWMA_DEFAULT_K      1.5

/* Numerical stability guards */
#define EWMA_MIN_VAR             1e-6
#define EWMA_MIN_SIGMA           1e-3

typedef struct {
    double alpha;      /* smoothing factor */
    double k;          /* z-score threshold */
    double mean;       /* exponentially weighted mean */
    double variance;   /* exponentially weighted variance */
    long   n;          /* observation count */
    float  last_score; /* cached z-score */
} ewma_model_t;

extern const algo_interface_t ewma_algo;

#endif /* ALGO_EWMA_H */
