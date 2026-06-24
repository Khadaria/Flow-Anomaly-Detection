/*
 * File: manhattan.c
 * Purpose: Manhattan distance anomaly detection algorithm.
 * Description: Streaming centroid distance. Builds centroid up to window_size.
 * Dependencies: manhattan.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "manhattan.h"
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
} ManhattanCtx;

static void* manhattan_init(uint32_t feature_count, const algo_params_t* params) {
    ManhattanCtx* ctx = (ManhattanCtx*)malloc(sizeof(ManhattanCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(ManhattanCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->centroid = (double*)calloc(feature_count, sizeof(double));

    return ctx;
}

static int manhattan_detect(void* ctx, const float* features, uint32_t feature_count) {
    ManhattanCtx* mc = (ManhattanCtx*)ctx;
    if (!mc || feature_count != mc->feature_count) return 0;

    if (mc->rows_processed < mc->params.window_size) {
        for (uint32_t f = 0; f < feature_count; f++) {
            mc->centroid[f] += (double)features[f];
        }
        mc->rows_processed++;

        if (mc->rows_processed == mc->params.window_size) {
            for (uint32_t f = 0; f < feature_count; f++) {
                mc->centroid[f] /= mc->params.window_size;
            }
        }
        mc->last_score = 0.0f;
        return 0;
    }

    double dist = 0;
    for (uint32_t f = 0; f < feature_count; f++) {
        dist += fabs((double)features[f] - mc->centroid[f]);
    }

    mc->last_score = (float)dist;
    return (mc->last_score >= mc->params.threshold) ? 1 : 0;
}

static float manhattan_score(void* ctx) {
    ManhattanCtx* mc = (ManhattanCtx*)ctx;
    return mc ? mc->last_score : 0.0f;
}

static uint32_t manhattan_model_bytes(void* ctx) {
    ManhattanCtx* mc = (ManhattanCtx*)ctx;
    if (!mc) return 0;
    return sizeof(ManhattanCtx) + (mc->feature_count * sizeof(double));
}

static void manhattan_destroy(void* ctx) {
    ManhattanCtx* mc = (ManhattanCtx*)ctx;
    if (!mc) return;

    if (mc->centroid) free(mc->centroid);
    free(mc);
}

static const algo_ops_t g_manhattan_ops = {
    .init = manhattan_init,
    .detect = manhattan_detect,
    .score = manhattan_score,
    .model_bytes = manhattan_model_bytes,
    .destroy = manhattan_destroy
};

const algo_ops_t* get_manhattan_ops(void) {
    return &g_manhattan_ops;
}
