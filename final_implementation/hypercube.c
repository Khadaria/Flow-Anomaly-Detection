/*
 * File: hypercube.c
 * Purpose: Hypercube anomaly detection algorithm.
 * Description: Streaming hypercube bounds. Builds min/max bounds up to window_size.
 * Dependencies: hypercube.h, <stdlib.h>, <float.h>, <string.h>
 */

#include "hypercube.h"
#include "config.h"
#include <stdlib.h>
#include <float.h>
#include <string.h>

typedef struct {
    algo_params_t params;
    uint32_t feature_count;
    uint32_t rows_processed;
    
    double* min_bound;
    double* max_bound;
    
    float last_score;
} HypercubeCtx;

static void* hypercube_init(uint32_t feature_count, const algo_params_t* params) {
    HypercubeCtx* ctx = (HypercubeCtx*)malloc(sizeof(HypercubeCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(HypercubeCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->min_bound = (double*)malloc(feature_count * sizeof(double));
    ctx->max_bound = (double*)malloc(feature_count * sizeof(double));

    if (ctx->min_bound && ctx->max_bound) {
        for (uint32_t i = 0; i < feature_count; i++) {
            ctx->min_bound[i] = DBL_MAX;
            ctx->max_bound[i] = -DBL_MAX;
        }
    }

    return ctx;
}

static int hypercube_detect(void* ctx, const float* features, uint32_t feature_count) {
    HypercubeCtx* hc = (HypercubeCtx*)ctx;
    if (!hc || feature_count != hc->feature_count) return 0;

    if (hc->rows_processed < hc->params.window_size) {
        for (uint32_t f = 0; f < feature_count; f++) {
            double v = (double)features[f];
            if (v < hc->min_bound[f]) hc->min_bound[f] = v;
            if (v > hc->max_bound[f]) hc->max_bound[f] = v;
        }
        hc->rows_processed++;
        hc->last_score = 0.0f;
        return 0;
    }

    double dist_outside = 0;
    for (uint32_t f = 0; f < feature_count; f++) {
        double v = (double)features[f];
        if (v < hc->min_bound[f]) {
            dist_outside += (hc->min_bound[f] - v);
        } else if (v > hc->max_bound[f]) {
            dist_outside += (v - hc->max_bound[f]);
        }
    }

    hc->last_score = (float)dist_outside;
    return (hc->last_score >= hc->params.threshold) ? 1 : 0;
}

static float hypercube_score(void* ctx) {
    HypercubeCtx* hc = (HypercubeCtx*)ctx;
    return hc ? hc->last_score : 0.0f;
}

static uint32_t hypercube_model_bytes(void* ctx) {
    HypercubeCtx* hc = (HypercubeCtx*)ctx;
    if (!hc) return 0;
    return sizeof(HypercubeCtx) + (hc->feature_count * sizeof(double) * 2);
}

static void hypercube_destroy(void* ctx) {
    HypercubeCtx* hc = (HypercubeCtx*)ctx;
    if (!hc) return;

    if (hc->min_bound) free(hc->min_bound);
    if (hc->max_bound) free(hc->max_bound);
    free(hc);
}

static const algo_ops_t g_hypercube_ops = {
    .init = hypercube_init,
    .detect = hypercube_detect,
    .score = hypercube_score,
    .model_bytes = hypercube_model_bytes,
    .destroy = hypercube_destroy
};

const algo_ops_t* get_hypercube_ops(void) {
    return &g_hypercube_ops;
}
