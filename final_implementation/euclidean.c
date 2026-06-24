/*
 * File: euclidean.c
 * Purpose: Euclidean distance anomaly detection algorithm.
 * Description: Streaming centroid distance. Builds centroid up to window_size.
 * Dependencies: euclidean.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "euclidean.h"
#include "config.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

typedef struct {
    algo_params_t params;
    uint32_t feature_count;
    uint32_t rows_processed;
    
    double* centroid;
    
    float last_score;
} EuclideanCtx;

static void* euclidean_init(uint32_t feature_count, const algo_params_t* params) {
    EuclideanCtx* ctx = (EuclideanCtx*)malloc(sizeof(EuclideanCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(EuclideanCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->centroid = (double*)calloc(feature_count, sizeof(double));

    return ctx;
}

static int euclidean_detect(void* ctx, const float* features, uint32_t feature_count) {
    EuclideanCtx* ec = (EuclideanCtx*)ctx;
    if (!ec || feature_count != ec->feature_count) return 0;

    if (ec->rows_processed < ec->params.window_size) {
        for (uint32_t f = 0; f < feature_count; f++) {
            ec->centroid[f] += (double)features[f];
        }
        ec->rows_processed++;

        if (ec->rows_processed == ec->params.window_size) {
            for (uint32_t f = 0; f < feature_count; f++) {
                ec->centroid[f] /= ec->params.window_size;
            }
        }
        ec->last_score = 0.0f;
        return 0;
    }

    double dist = 0;
    for (uint32_t f = 0; f < feature_count; f++) {
        double diff = (double)features[f] - ec->centroid[f];
        dist += diff * diff;
    }

    ec->last_score = (float)sqrt(dist);
    return (ec->last_score >= ec->params.threshold) ? 1 : 0;
}

static float euclidean_score(void* ctx) {
    EuclideanCtx* ec = (EuclideanCtx*)ctx;
    return ec ? ec->last_score : 0.0f;
}

static uint32_t euclidean_model_bytes(void* ctx) {
    EuclideanCtx* ec = (EuclideanCtx*)ctx;
    if (!ec) return 0;
    return sizeof(EuclideanCtx) + (ec->feature_count * sizeof(double));
}

static void euclidean_destroy(void* ctx) {
    EuclideanCtx* ec = (EuclideanCtx*)ctx;
    if (!ec) return;

    if (ec->centroid) free(ec->centroid);
    free(ec);
}

static const algo_ops_t g_euclidean_ops = {
    .init = euclidean_init,
    .detect = euclidean_detect,
    .score = euclidean_score,
    .model_bytes = euclidean_model_bytes,
    .destroy = euclidean_destroy
};

const algo_ops_t* get_euclidean_ops(void) {
    return &g_euclidean_ops;
}
