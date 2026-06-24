/*
 * File: epsdensity.c
 * Purpose: Epsilon density anomaly detection algorithm.
 * Description: Buffers up to window_size items to estimate dataset density locally.
 * Dependencies: epsdensity.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "epsdensity.h"
#include "config.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

#define EPSDENSITY_EPSILON 1.5

typedef struct {
    algo_params_t params;
    uint32_t feature_count;
    uint32_t rows_processed;
    
    double** history;
    uint32_t history_capacity;
    uint32_t history_count;
    
    float last_score;
} EpsDensityCtx;

static void* epsdensity_init(uint32_t feature_count, const algo_params_t* params) {
    EpsDensityCtx* ctx = (EpsDensityCtx*)malloc(sizeof(EpsDensityCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(EpsDensityCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->history_capacity = ctx->params.window_size;
    if (ctx->history_capacity == 0) ctx->history_capacity = DEFAULT_WINDOW_SIZE;

    ctx->history = (double**)malloc(ctx->history_capacity * sizeof(double*));
    for (uint32_t i = 0; i < ctx->history_capacity; i++) {
        ctx->history[i] = (double*)malloc(feature_count * sizeof(double));
    }

    return ctx;
}

static int epsdensity_detect(void* ctx, const float* features, uint32_t feature_count) {
    EpsDensityCtx* ed = (EpsDensityCtx*)ctx;
    if (!ed || feature_count != ed->feature_count) return 0;

    if (ed->rows_processed < ed->history_capacity) {
        for (uint32_t f = 0; f < feature_count; f++) {
            ed->history[ed->rows_processed][f] = (double)features[f];
        }
        ed->rows_processed++;
        ed->history_count++;
        ed->last_score = 0.0f;
        return 0;
    }

    int neighbors = 0;
    for (uint32_t i = 0; i < ed->history_count; i++) {
        double dist = 0;
        for (uint32_t f = 0; f < feature_count; f++) {
            double d = (double)features[f] - ed->history[i][f];
            dist += d * d;
        }
        if (sqrt(dist) <= EPSDENSITY_EPSILON) {
            neighbors++;
        }
    }

    if (neighbors == 0) {
        ed->last_score = 1000.0f;
    } else {
        ed->last_score = (float)(1.0 / neighbors);
    }

    /* Optional: stream update by replacing oldest item (rolling window logic)
     * For this implementation, we preserve the burn-in model approach. */

    return (ed->last_score >= ed->params.threshold) ? 1 : 0;
}

static float epsdensity_score(void* ctx) {
    EpsDensityCtx* ed = (EpsDensityCtx*)ctx;
    return ed ? ed->last_score : 0.0f;
}

static uint32_t epsdensity_model_bytes(void* ctx) {
    EpsDensityCtx* ed = (EpsDensityCtx*)ctx;
    if (!ed) return 0;
    uint32_t bytes = sizeof(EpsDensityCtx);
    bytes += ed->history_capacity * ed->feature_count * sizeof(double);
    return bytes;
}

static void epsdensity_destroy(void* ctx) {
    EpsDensityCtx* ed = (EpsDensityCtx*)ctx;
    if (!ed) return;

    if (ed->history) {
        for (uint32_t i = 0; i < ed->history_capacity; i++) {
            free(ed->history[i]);
        }
        free(ed->history);
    }
    free(ed);
}

static const algo_ops_t g_epsdensity_ops = {
    .init = epsdensity_init,
    .detect = epsdensity_detect,
    .score = epsdensity_score,
    .model_bytes = epsdensity_model_bytes,
    .destroy = epsdensity_destroy
};

const algo_ops_t* get_epsdensity_ops(void) {
    return &g_epsdensity_ops;
}
