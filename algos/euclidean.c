/******************************************************************************
 * File: euclidean.c
 *
 * Purpose:
 * Implements the Euclidean Distance algorithm for anomaly detection.
 * During the training phase, it calculates the centroid (mean feature vector)
 * of the historical data. During inference, it computes the L2 distance 
 * between the new sample and the centroid, using the distance as the score.
 ******************************************************************************/
#include "euclidean.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdlib.h>

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * euclidean_model_t
 *
 * Internal state for the Euclidean model.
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
} euclidean_model_t;

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates the Euclidean model state and initializes the centroid array
 * to zeros.
 *
 * Parameters:
 *   config - Hyperparameters (euclid.threshold).
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated euclidean_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    // We allocate memory for the model.
    euclidean_model_t *model = (euclidean_model_t*)track_malloc(sizeof(euclidean_model_t));
    if (model) {
        // Assume maximum features since we don't have global config here anymore,
        // or we could use the dataset's num_features during train.
        // For Euclidean, it's safer to zero out everything.
        for (size_t i = 0; i < MAX_FEATURES; i++) {
            model->mu[i] = 0.0f;
        }
        model->num_features = 0;
        model->threshold = config ? config->euclid.threshold : 2.0f;
    }
    return model;
}

/*
 * train()
 *
 * Computes the geometric centroid (mean) of the training dataset.
 * It sums all feature vectors and divides by the sample count.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Euclidean model.
 *   samples   - Array of historical training samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    euclidean_model_t *model = (euclidean_model_t*)model_ptr;
    
    // We can infer num_features from the dataset, but since we don't pass it, 
    // let's assume MAX_FEATURES or pass it through config. 
    // Wait, the interface doesn't pass num_features to train. 
    // Let's just use MAX_FEATURES for now, or we can check the non-zero features.
    // Actually, in config.h we defined MAX_FEATURES as 12. Let's just compute mean for all 12.
    // Any unused feature will be 0.0, so mean is 0.0, diff is 0.0. No harm.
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
 * Calculates the Euclidean (L2) distance between an incoming sample
 * and the learned centroid.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Euclidean model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct where the score is the L2 distance.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    euclidean_model_t *model = (euclidean_model_t*)model_ptr;
    float sum_sq = 0.0f;
    
    for (size_t j = 0; j < model->num_features; j++) {
        float diff = s->x[j] - model->mu[j];
        sum_sq += diff * diff;
    }
    
    p.score = sqrtf(sum_sq);
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Frees the memory allocated for the model.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Euclidean model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(euclidean_model_t));
    }
}

const algo_interface_t algo_euclidean = {
    .name = "Euclidean",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
