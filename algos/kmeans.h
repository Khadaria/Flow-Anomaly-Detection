#ifndef KMEANS_H
#define KMEANS_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#define KMEANS_MAX_CLUSTERS 16

typedef struct {
    int k;
    int warmup;
    
    double centroid[KMEANS_MAX_CLUSTERS][MAX_FEATURES];
    long count[KMEANS_MAX_CLUSTERS];
    
    long rows_seen;
} kmeans_model_t;

extern const algo_interface_t kmeans_algo;

#endif
