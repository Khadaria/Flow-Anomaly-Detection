/******************************************************************************
 * File: manhattan.c
 *
 * Purpose:
 * Implements the Manhattan Distance algorithm for anomaly detection.
 * During training, the centroid (mean of historical data) is calculated. 
 * During testing, the anomaly score is defined as the sum of absolute 
 * differences between the new sample's features and the centroid's features.
 * Manhattan distance is often more robust to high-dimensional outliers than Euclidean.
 ******************************************************************************/
#include "manhattan.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdlib.h>

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * manhattan_model_t
 *
 * Internal state for the Manhattan model.
 *
 * Members:
 *   mu           - Array storing the mean (centroid) for each feature.
 *   num_features - Number of features being tracked.
 *   threshold    - Cutoff distance above which a sample is deemed anomalous.
 */
typedef struct {
    float mu[MAX_FEATURES];
    size_t num_features;
    float threshold;
} manhattan_model_t;

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates the Manhattan model state and initializes the centroid array
 * to zeros.
 *
 * Parameters:
 *   config - Hyperparameters (manhattan.threshold).
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated manhattan_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    manhattan_model_t *model = (manhattan_model_t*)track_malloc(sizeof(manhattan_model_t));
    if (model) {
        for (size_t i = 0; i < MAX_FEATURES; i++) {
            model->mu[i] = 0.0f;
        }
        model->num_features = 0;
        model->threshold = config ? config->manhattan.threshold : 5.0f;
    }
    return model;
}

/*
 * train()
 *
 * Computes the geometric centroid (mean) of the training dataset.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Manhattan model.
 *   samples   - Array of historical training samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    manhattan_model_t *model = (manhattan_model_t*)model_ptr;
    model->num_features = MAX_FEATURES;
    
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < model->num_features; j++) {
            model->mu[j] += samples[i].x[j];
        }
    }
    
    for (size_t j = 0; j < model->num_features; j++) {
        model->mu[j] /= (float)count;
    }
}

/*
 * predict()
 *
 * Calculates the Manhattan (L1) distance between an incoming sample
 * and the learned centroid.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Manhattan model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct where the score is the L1 distance.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    manhattan_model_t *model = (manhattan_model_t*)model_ptr;
    float sum_abs = 0.0f;
    
    for (size_t j = 0; j < model->num_features; j++) {
        float diff = s->x[j] - model->mu[j];
        sum_abs += fabsf(diff);
    }
    
    p.score = sum_abs;
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Frees the memory allocated for the model.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Manhattan model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(manhattan_model_t));
    }
}

const algo_interface_t algo_manhattan = {
    .name = "Manhattan",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
