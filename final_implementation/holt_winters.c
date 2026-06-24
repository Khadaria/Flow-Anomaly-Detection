/*
 * File: holt_winters.c
 * Purpose: Holt-Winters anomaly detection algorithm.
 * Description: Triple exponential smoothing. Only evaluates the first feature by default.
 * Dependencies: holt_winters.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "holt_winters.h"
#include "config.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

#define HW_SEASON_LENGTH 60
#define HW_ALPHA 0.5
#define HW_BETA 0.2
#define HW_GAMMA 0.4
#define HW_RESIDUAL_THRESHOLD 2.0

typedef struct {
    double level;
    double trend;
    double seasonal[HW_SEASON_LENGTH];
    int season_idx;
    double residual_mean;
    double residual_variance;
    int n_updates;
    
    algo_params_t params;
    uint32_t feature_count;
    float last_score;
    
    int is_initialized;
} HoltWintersCtx;

static void* holt_winters_init(uint32_t feature_count, const algo_params_t* params) {
    HoltWintersCtx* ctx = (HoltWintersCtx*)malloc(sizeof(HoltWintersCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(HoltWintersCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->is_initialized = 0;
    return ctx;
}

static void init_hw_internal(HoltWintersCtx* hw, double initial_val) {
    hw->level = initial_val;
    hw->trend = 0.0;
    for (int i = 0; i < HW_SEASON_LENGTH; i++) {
        hw->seasonal[i] = 1.0; 
    }
    hw->season_idx = 0;
    hw->residual_mean = 0.0;
    hw->residual_variance = 1.0;
    hw->n_updates = 0;
    hw->is_initialized = 1;
}

static int holt_winters_detect(void* ctx, const float* features, uint32_t feature_count) {
    HoltWintersCtx* hw = (HoltWintersCtx*)ctx;
    if (!hw || feature_count == 0) return 0;

    /* Typically Holt Winters operates on a single time series dimension.
       We will use features[1] if available, otherwise features[0], aligning with original main_ts.c
       which did: evaluate_hw_ts_anomaly(&hw, records[i].features[1], thresh) */
    double current_val = (feature_count > 1) ? (double)features[1] : (double)features[0];

    if (!hw->is_initialized) {
        init_hw_internal(hw, current_val);
    }

    double current_season = hw->seasonal[hw->season_idx];
    double expected = (hw->level + hw->trend) * current_season;
    
    double new_level = HW_ALPHA * (current_val / current_season) + (1 - HW_ALPHA) * (hw->level + hw->trend);
    double new_trend = HW_BETA * (new_level - hw->level) + (1 - HW_BETA) * hw->trend;
    double new_season = HW_GAMMA * (current_val / new_level) + (1 - HW_GAMMA) * current_season;
    
    hw->level = new_level;
    hw->trend = new_trend;
    hw->seasonal[hw->season_idx] = new_season;
    hw->season_idx = (hw->season_idx + 1) % HW_SEASON_LENGTH;
    
    double residual = fabs(current_val - expected);
    hw->n_updates++;
    
    if (hw->n_updates == 1) {
        hw->residual_mean = residual;
        hw->residual_variance = 0.0;
    } else {
        double old_mean = hw->residual_mean;
        hw->residual_mean += (residual - old_mean) / hw->n_updates;
        hw->residual_variance += (residual - old_mean) * (residual - hw->residual_mean);
    }
    
    double std_dev = sqrt(hw->residual_variance / hw->n_updates);
    if (std_dev < 0.001) std_dev = 0.001; 
    
    double z_score = fabs(residual - hw->residual_mean) / std_dev;
    
    hw->last_score = (float)z_score;
    
    /* We use the unified threshold logic, though the original used HW_RESIDUAL_THRESHOLD sometimes.
       The prompt says: "use supplied value [from params]". */
    return (hw->last_score >= hw->params.threshold) ? 1 : 0;
}

static float holt_winters_score(void* ctx) {
    HoltWintersCtx* hw = (HoltWintersCtx*)ctx;
    return hw ? hw->last_score : 0.0f;
}

static uint32_t holt_winters_model_bytes(void* ctx) {
    if (!ctx) return 0;
    return sizeof(HoltWintersCtx);
}

static void holt_winters_destroy(void* ctx) {
    if (ctx) free(ctx);
}

static const algo_ops_t g_holt_winters_ops = {
    .init = holt_winters_init,
    .detect = holt_winters_detect,
    .score = holt_winters_score,
    .model_bytes = holt_winters_model_bytes,
    .destroy = holt_winters_destroy
};

const algo_ops_t* get_holt_winters_ops(void) {
    return &g_holt_winters_ops;
}
