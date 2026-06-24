/*
 * File: mahalanobis.c
 * Purpose: Mahalanobis distance anomaly detection algorithm.
 * Description: Streaming covariance tracking over burn-in, then scores Mahalanobis distance.
 * Dependencies: mahalanobis.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "mahalanobis.h"
#include "config.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

typedef struct {
    algo_params_t params;
    uint32_t feature_count;
    uint32_t rows_processed;
    
    double* centroid;
    double** cov;
    double** inv_cov;
    
    double** history;
    
    float last_score;
} MahalanobisCtx;

static int invert_matrix(double** m, double** invOut, int n) {
    double** a = (double**)malloc(n * sizeof(double*));
    for (int i = 0; i < n; i++) {
        a[i] = (double*)malloc(2 * n * sizeof(double));
        for (int j = 0; j < n; j++) {
            a[i][j] = m[i][j];
            a[i][j + n] = (i == j) ? 1.0 : 0.0;
        }
    }

    for (int i = 0; i < n; i++) {
        if (a[i][i] == 0.0) {
            int swap = i + 1;
            while (swap < n && a[swap][i] == 0.0) swap++;
            if (swap == n) {
                for (int k = 0; k < n; k++) free(a[k]);
                free(a);
                return 0; /* Singular */
            }
            for (int j = 0; j < 2 * n; j++) {
                double temp = a[i][j];
                a[i][j] = a[swap][j];
                a[swap][j] = temp;
            }
        }
        
        double diag = a[i][i];
        for (int j = 0; j < 2 * n; j++) {
            a[i][j] /= diag;
        }
        
        for (int k = 0; k < n; k++) {
            if (k != i) {
                double factor = a[k][i];
                for (int j = 0; j < 2 * n; j++) {
                    a[k][j] -= factor * a[i][j];
                }
            }
        }
    }

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            invOut[i][j] = a[i][j + n];
        }
    }

    for (int i = 0; i < n; i++) free(a[i]);
    free(a);
    return 1;
}

static void* mahalanobis_init(uint32_t feature_count, const algo_params_t* params) {
    MahalanobisCtx* ctx = (MahalanobisCtx*)malloc(sizeof(MahalanobisCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(MahalanobisCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->centroid = (double*)calloc(feature_count, sizeof(double));
    ctx->cov = (double**)malloc(feature_count * sizeof(double*));
    ctx->inv_cov = (double**)malloc(feature_count * sizeof(double*));
    for (uint32_t i = 0; i < feature_count; i++) {
        ctx->cov[i] = (double*)calloc(feature_count, sizeof(double));
        ctx->inv_cov[i] = (double*)calloc(feature_count, sizeof(double));
    }

    ctx->history = (double**)malloc(ctx->params.window_size * sizeof(double*));
    for (uint32_t i = 0; i < ctx->params.window_size; i++) {
        ctx->history[i] = (double*)malloc(feature_count * sizeof(double));
    }

    return ctx;
}

static int mahalanobis_detect(void* ctx, const float* features, uint32_t feature_count) {
    MahalanobisCtx* mc = (MahalanobisCtx*)ctx;
    if (!mc || feature_count != mc->feature_count) return 0;

    if (mc->rows_processed < mc->params.window_size) {
        for (uint32_t f = 0; f < feature_count; f++) {
            double v = (double)features[f];
            mc->history[mc->rows_processed][f] = v;
            mc->centroid[f] += v;
        }
        mc->rows_processed++;

        if (mc->rows_processed == mc->params.window_size) {
            for (uint32_t f = 0; f < feature_count; f++) {
                mc->centroid[f] /= mc->params.window_size;
            }

            for (uint32_t i = 0; i < mc->params.window_size; i++) {
                for (uint32_t f1 = 0; f1 < feature_count; f1++) {
                    for (uint32_t f2 = 0; f2 < feature_count; f2++) {
                        mc->cov[f1][f2] += (mc->history[i][f1] - mc->centroid[f1]) * 
                                           (mc->history[i][f2] - mc->centroid[f2]);
                    }
                }
            }

            for (uint32_t f1 = 0; f1 < feature_count; f1++) {
                for (uint32_t f2 = 0; f2 < feature_count; f2++) {
                    mc->cov[f1][f2] /= (mc->params.window_size > 1 ? mc->params.window_size - 1 : 1);
                }
            }

            if (!invert_matrix(mc->cov, mc->inv_cov, feature_count)) {
                for (uint32_t i = 0; i < feature_count; i++) mc->inv_cov[i][i] = 1.0;
            }
        }
        mc->last_score = 0.0f;
        return 0;
    }

    double* diff = (double*)malloc(feature_count * sizeof(double));
    for (uint32_t f = 0; f < feature_count; f++) {
        diff[f] = (double)features[f] - mc->centroid[f];
    }
    
    double dist = 0;
    for (uint32_t i = 0; i < feature_count; i++) {
        double row_sum = 0;
        for (uint32_t j = 0; j < feature_count; j++) {
            row_sum += diff[j] * mc->inv_cov[j][i];
        }
        dist += row_sum * diff[i];
    }
    free(diff);

    mc->last_score = (float)sqrt(fabs(dist));
    return (mc->last_score >= mc->params.threshold) ? 1 : 0;
}

static float mahalanobis_score(void* ctx) {
    MahalanobisCtx* mc = (MahalanobisCtx*)ctx;
    return mc ? mc->last_score : 0.0f;
}

static uint32_t mahalanobis_model_bytes(void* ctx) {
    MahalanobisCtx* mc = (MahalanobisCtx*)ctx;
    if (!mc) return 0;
    uint32_t bytes = sizeof(MahalanobisCtx);
    bytes += mc->feature_count * sizeof(double);
    bytes += 2 * mc->feature_count * mc->feature_count * sizeof(double);
    bytes += mc->params.window_size * mc->feature_count * sizeof(double);
    return bytes;
}

static void mahalanobis_destroy(void* ctx) {
    MahalanobisCtx* mc = (MahalanobisCtx*)ctx;
    if (!mc) return;

    if (mc->centroid) free(mc->centroid);
    if (mc->cov) {
        for (uint32_t i = 0; i < mc->feature_count; i++) free(mc->cov[i]);
        free(mc->cov);
    }
    if (mc->inv_cov) {
        for (uint32_t i = 0; i < mc->feature_count; i++) free(mc->inv_cov[i]);
        free(mc->inv_cov);
    }
    if (mc->history) {
        for (uint32_t i = 0; i < mc->params.window_size; i++) free(mc->history[i]);
        free(mc->history);
    }
    free(mc);
}

static const algo_ops_t g_mahalanobis_ops = {
    .init = mahalanobis_init,
    .detect = mahalanobis_detect,
    .score = mahalanobis_score,
    .model_bytes = mahalanobis_model_bytes,
    .destroy = mahalanobis_destroy
};

const algo_ops_t* get_mahalanobis_ops(void) {
    return &g_mahalanobis_ops;
}
