/******************************************************************************
 * File: adwin.c
 *
 * Purpose:
 * Implements the ADWIN concept drift detection algorithm.
 * Dynamically partitions a sliding window of historical data into two
 * sub-windows and tests the null hypothesis that their means are equal.
 * If the difference exceeds the calculated Hoeffding bound (epsilon),
 * a drift is flagged.
 *
 * Algorithm Flow:
 * 1. Read sample and compute its feature mean.
 * 2. Append mean to a circular buffer window.
 * 3. Split the window at multiple cut-points.
 * 4. For each split, compute the mean of the left and right sub-windows.
 * 5. Compute the Hoeffding bound based on window size and confidence delta.
 * 6. If the absolute difference between means > Hoeffding bound, report drift.
 ******************************************************************************/
#include "adwin.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

/*=========================================================
                Utility Functions
=========================================================*/

/*
 * adwin_get_at()
 *
 * Helper function to read from the circular window buffer treating it
 * as a flat linear array starting from the oldest element.
 *
 * Parameters:
 *   a   - Pointer to the ADWIN model.
 *   idx - Logical index (0 = oldest element, size-1 = newest element).
 *
 * Return:
 *   The stored double value at the requested index.
 */
static double adwin_get_at(const adwin_model_t *a, int idx) {
    return a->window[(a->head + idx) % ADWIN_MAX_WINDOW];
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the ADWIN model state.
 *
 * Parameters:
 *   config - Hyperparameter configuration (uses config->adwin.delta).
 *   schema - The dataset schema (unused by ADWIN).
 *
 * Return:
 *   Pointer to the initialized adwin_model_t, or NULL on failure.
 */

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    adwin_model_t *model = (adwin_model_t*)track_malloc(sizeof(adwin_model_t));
    if (model) {
        model->head = 0;
        model->size = 0;
        model->total_n = 0;
        model->last_score = 0.0;
        model->delta = config ? config->adwin.delta : 0.002;
        model->threshold = config ? config->adwin.threshold : 1.0f;
    }
    return model;
}

/*
 * update_model()
 *
 * Core ADWIN logic. Updates the sliding window and tests for drift.
 *
 * Math (Hoeffding Bound):
 *   eps = sqrt( (1 / 2m) * ln(4n / delta) )
 *   where m = harmonic mean of the two sub-window sizes (n0 * n1) / (n0 + n1)
 *         n = total samples seen
 *
 * Parameters:
 *   model - Pointer to the ADWIN model state.
 *   s     - New sample to ingest.
 *
 * Return:
 *   None (Updates model->last_score internally).
 */
static void update_model(adwin_model_t *model, const Sample *s) {
    double sum = 0.0;
    for (int i = 0; i < MAX_FEATURES; i++) {
        sum += s->x[i];
    }
    double mean_feat = sum / MAX_FEATURES;

    model->total_n++;
    model->last_score = 0.0;

    if (model->size < ADWIN_MAX_WINDOW) {
        int pos = (model->head + model->size) % ADWIN_MAX_WINDOW;
        model->window[pos] = mean_feat;
        model->size++;
    } else {
        model->window[model->head] = mean_feat;
        model->head = (model->head + 1) % ADWIN_MAX_WINDOW;
    }

    if (model->size < ADWIN_MIN_WINDOW) return;

    double total_sum = 0.0;
    for (int i = 0; i < model->size; i++) {
        total_sum += adwin_get_at(model, i);
    }

    for (int k = ADWIN_MIN_SUBWINDOW; k < model->size - ADWIN_MIN_SUBWINDOW; k *= ADWIN_SPLIT_GROWTH) {
        double prefix = 0.0;
        for (int i = 0; i < k; i++) prefix += adwin_get_at(model, i);

        int n0 = k;
        int n1 = model->size - k;

        double mu0 = prefix / n0;
        double mu1 = (total_sum - prefix) / n1;

        double m = (double)(n0 * n1) / (n0 + n1);
        double eps = sqrt((1.0 / (2.0 * m)) * log(ADWIN_CONFIDENCE_NUM * model->total_n / model->delta));

        double ratio = fabs(mu0 - mu1) / (eps + 1e-6);
        if (ratio > model->last_score) model->last_score = ratio;
    }
}

/*
 * train()
 *
 * Warm-starts the ADWIN algorithm by processing the historical dataset.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the ADWIN model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples in the array.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    adwin_model_t *model = (adwin_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

/*
 * predict()
 *
 * Updates the ADWIN window with a new sample and computes the drift ratio.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the ADWIN model.
 *   s         - The new sample to process.
 *
 * Return:
 *   Prediction struct with the maximum calculated drift ratio as the score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    adwin_model_t *model = (adwin_model_t*)model_ptr;
    update_model(model, s);
    p.score = (float)model->last_score;
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Frees memory allocated by init() and updates the global tracking counter.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the ADWIN model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(adwin_model_t)) {
            g_allocated_memory -= sizeof(adwin_model_t);
        } else {
            g_allocated_memory = 0;
        }
        track_free(model_ptr, sizeof(adwin_model_t));
    }
}

const algo_interface_t adwin_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
