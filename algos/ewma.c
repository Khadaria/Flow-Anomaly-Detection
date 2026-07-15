/******************************************************************************
 * File: ewma.c
 *
 * Purpose:
 * Implements the EWMA anomaly detection algorithm.
 * Calculates an adaptive mean and variance. The anomaly score is the z-score 
 * of the incoming sample against this distribution. To prevent the model from 
 * adapting to anomalies (model poisoning), the running statistics are not 
 * updated when an anomaly is flagged (Robust baseline).
 ******************************************************************************/
#include "ewma.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the EWMA state, loading the smoothing factor (alpha)
 * and the threshold limit (k) from the configuration.
 *
 * Parameters:
 *   config - Hyperparameter configuration.
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated ewma_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    ewma_model_t *e = (ewma_model_t *)track_calloc(1, sizeof(ewma_model_t));
    if (!e) return NULL;

    e->alpha = config ? config->ewma.alpha : 0.0;
    e->k = config ? config->ewma.k : 0.0;
    
    if (e->alpha <= 0.0 || e->alpha > 1.0)
        e->alpha = EWMA_DEFAULT_ALPHA;
    if (e->k <= 0.0)
        e->k = EWMA_DEFAULT_K;
    return e;
}

/*
 * update_model()
 *
 * Updates the running mean and variance using the new sample.
 * If the sample triggers an alarm (z-score > k), the model skips updating
 * the mean and variance to remain robust against outlier poisoning.
 *
 * Parameters:
 *   e - Pointer to the active EWMA model.
 *   s - The new sample.
 *
 * Return:
 *   None
 */
static void update_model(ewma_model_t *e, const Sample *s) {
    double sum = 0.0;
    for (int i = 0; i < MAX_FEATURES; i++) {
        sum += s->x[i];
    }
    double mean_feat = sum / MAX_FEATURES;

    if (e->n == 0) {
        e->mean = mean_feat;
        e->variance = EWMA_MIN_VAR;
        e->last_score = 0.0f;
        e->n = 1;
        return;
    }

    double diff = mean_feat - e->mean;
    double sigma = sqrt(e->variance > EWMA_MIN_VAR ? e->variance : EWMA_MIN_VAR);
    if (sigma < EWMA_MIN_SIGMA)
        sigma = EWMA_MIN_SIGMA;

    double z = fabs(diff) / sigma;
    e->last_score = (float)z;
    int alarm = (z > e->k) ? 1 : 0;

    /* Robust baseline: skip mean/var adaptation when alarmed. */
    if (!alarm) {
        double old_mean = e->mean;
        e->mean = e->alpha * mean_feat + (1.0 - e->alpha) * e->mean;
        e->variance = e->alpha * (mean_feat - old_mean) * (mean_feat - old_mean)
                    + (1.0 - e->alpha) * e->variance;
        if (e->variance < EWMA_MIN_VAR)
            e->variance = EWMA_MIN_VAR;
    }

    e->n++;
}

/*
 * train()
 *
 * Warm-starts the algorithm by sequentially feeding the historical dataset
 * into the update logic.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the EWMA model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    ewma_model_t *model = (ewma_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

/*
 * predict()
 *
 * Generates an anomaly score (z-score) for the incoming sample.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the EWMA model.
 *   s         - The new sample.
 *
 * Return:
 *   Prediction struct containing the score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    ewma_model_t *model = (ewma_model_t*)model_ptr;
    update_model(model, s);
    p.score = model->last_score;
    p.y_pred = (p.score > model->k) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Deallocates the model and manages global memory accounting.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the EWMA model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(ewma_model_t)) {
            g_allocated_memory -= sizeof(ewma_model_t);
        } else {
            g_allocated_memory = 0;
        }
        track_free(model_ptr, sizeof(ewma_model_t));
    }
}

const algo_interface_t ewma_algo = {
    .name = "ewma",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
