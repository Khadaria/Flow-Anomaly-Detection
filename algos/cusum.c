/******************************************************************************
 * File: cusum.c
 *
 * Purpose:
 * Implements the CUSUM anomaly detection algorithm.
 * Maintains a running mean and variance of the data stream using Welford's 
 * online algorithm, combined with an Exponential Moving Average (EMA).
 * It accumulates deviations (z-scores) that exceed a defined drift threshold,
 * maintaining separate positive and negative cumulative sums.
 ******************************************************************************/
#include "cusum.h"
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
 * Allocates and initializes the CUSUM model state, setting up parameters
 * like drift (k) and threshold (h).
 *
 * Parameters:
 *   config - Global configuration containing CUSUM-specific thresholds.
 *   schema - Unused by CUSUM.
 *
 * Return:
 *   Opaque pointer to the newly allocated cusum_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    cusum_model_t *model = (cusum_model_t*)track_malloc(sizeof(cusum_model_t));
    if (model) {
        model->threshold = config ? config->cusum.threshold : 5.0;
        model->drift = config ? config->cusum.drift : 0.05;
        model->pos_sum = 0.0;
        model->neg_sum = 0.0;
        model->mu = 0.0;
        model->M2 = 0.0;
        model->n = 0;
    }
    return model;
}

/*
 * update_model()
 *
 * Core CUSUM update logic.
 * Calculates the mean feature value across all columns.
 * Updates the global mean and variance using Welford's algorithm.
 * Computes the z-score of the new sample.
 * Accumulates the z-score minus the drift parameter into the positive/negative sums.
 *
 * Parameters:
 *   model - Pointer to the active CUSUM model.
 *   s     - New sample to process.
 *
 * Return:
 *   None
 */
static void update_model(cusum_model_t *model, const Sample *s) {
    double sum = 0.0;
    for (int i = 0; i < MAX_FEATURES; i++) {
        sum += s->x[i];
    }
    double mean_feat = sum / MAX_FEATURES;

    model->n++;
    double delta = mean_feat - model->mu;
    model->mu += delta / model->n;
    model->M2 += delta * (mean_feat - model->mu);

    if (model->n < CUSUM_WARMUP_SAMPLES) return;

    double sigma = sqrt(model->M2 / model->n);
    double z = (mean_feat - model->mu) / (sigma + 1e-6);

    model->mu = (1.0 - CUSUM_EMA_ALPHA) * model->mu + CUSUM_EMA_ALPHA * mean_feat;

    model->pos_sum += z - model->drift;
    if (model->pos_sum < 0.0) model->pos_sum = 0.0;

    model->neg_sum += -z - model->drift;
    if (model->neg_sum < 0.0) model->neg_sum = 0.0;
}

/*
 * train()
 *
 * Warm-starts the CUSUM algorithm by running the historical data through
 * the update loop, building the initial mean and variance.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CUSUM model.
 *   samples   - Array of training samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    cusum_model_t *model = (cusum_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

/*
 * predict()
 *
 * Processes a single incoming sample and returns the anomaly score.
 * The score is the maximum of the positive and negative cumulative sums.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CUSUM model.
 *   s         - The new sample.
 *
 * Return:
 *   Prediction struct with the maximum accumulated CUSUM score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    cusum_model_t *model = (cusum_model_t*)model_ptr;
    update_model(model, s);
    p.score = (float)(model->pos_sum > model->neg_sum ? model->pos_sum : model->neg_sum);
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Deallocates the model and updates the global memory counter.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CUSUM model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(cusum_model_t)) {
            g_allocated_memory -= sizeof(cusum_model_t);
        } else {
            g_allocated_memory = 0;
        }
        track_free(model_ptr, sizeof(cusum_model_t));
    }
}

const algo_interface_t cusum_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
