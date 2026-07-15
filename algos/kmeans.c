/******************************************************************************
 * File: kmeans.c
 *
 * Purpose:
 * Implements the online K-Means clustering algorithm for anomaly detection.
 * Maintains K centroids and updates them incrementally as new samples arrive.
 * The anomaly score is defined as the Euclidean distance to the nearest 
 * centroid.
 ******************************************************************************/
#include "kmeans.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * sq_dist()
 *
 * Computes the squared Euclidean distance between two feature vectors.
 * Avoiding the square root during distance comparisons improves performance.
 *
 * Parameters:
 *   a - First feature vector (float).
 *   b - Second feature vector (double, the centroid).
 *
 * Return:
 *   Squared distance.
 */
static double sq_dist(const float *a, const double *b) {
    double s = 0.0;
    for (int i = 0; i < MAX_FEATURES; ++i) { 
        double x = (double)a[i] - b[i]; 
        s += x * x; 
    }
    return s;
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the K-Means state, setting up the number of 
 * clusters (k) and the warmup period, then zeroing out all centroids.
 *
 * Parameters:
 *   config - Hyperparameters (k, warmup).
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated kmeans_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    kmeans_model_t *model = (kmeans_model_t*)track_malloc(sizeof(kmeans_model_t));
    if (model) {
        model->k = config ? config->kmeans.k : 2;
        if (model->k < 1) model->k = 1;
        if (model->k > KMEANS_MAX_CLUSTERS) model->k = KMEANS_MAX_CLUSTERS;
        
        model->warmup = config ? config->kmeans.warmup : 200;
        model->threshold = config ? config->kmeans.threshold : 1.5f;
        
        for (int i = 0; i < KMEANS_MAX_CLUSTERS; i++) {
            for (int j = 0; j < MAX_FEATURES; j++) {
                model->centroid[i][j] = 0.0;
            }
            model->count[i] = 0;
        }
        model->rows_seen = 0;
    }
    return model;
}

/*
 * train()
 *
 * Trains the K-Means model using historical data. 
 * During the warmup phase, samples are distributed sequentially among clusters 
 * to seed the initial centroids. After warmup, each sample is assigned to the 
 * nearest centroid, which is then updated using a decaying learning rate.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the K-Means model.
 *   samples   - Array of historical training samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    kmeans_model_t *model = (kmeans_model_t*)model_ptr;
    
    for (size_t i = 0; i < count; i++) {
        const Sample *s = &samples[i];
        
        if (model->rows_seen < model->warmup) {
            int k = (int)(model->rows_seen % model->k);
            for (int f = 0; f < MAX_FEATURES; f++) {
                model->centroid[k][f] = (model->centroid[k][f] * model->count[k] + s->x[f]) / (model->count[k] + 1);
            }
            model->count[k]++;
        } else {
            int best = 0;
            double bestD = sq_dist(s->x, model->centroid[0]);
            for (int k = 1; k < model->k; ++k) {
                double d = sq_dist(s->x, model->centroid[k]);
                if (d < bestD) { bestD = d; best = k; }
            }
            
            model->count[best]++;
            double lr = 1.0 / (double)model->count[best];
            for (int f = 0; f < MAX_FEATURES; ++f) {
                model->centroid[best][f] += lr * (s->x[f] - model->centroid[best][f]);
            }
        }
        model->rows_seen++;
    }
}

/*
 * predict()
 *
 * Computes the anomaly score for a new sample by finding the distance 
 * to the nearest cluster centroid. It also performs a mini-batch update 
 * to the nearest centroid to adapt to concept drift during testing.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the K-Means model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct containing the raw Euclidean distance as the score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    kmeans_model_t *model = (kmeans_model_t*)model_ptr;
    
    int best = 0;
    double bestD = sq_dist(s->x, model->centroid[0]);
    for (int k = 1; k < model->k; ++k) {
        double d = sq_dist(s->x, model->centroid[k]);
        if (d < bestD) { bestD = d; best = k; }
    }
    
    p.score = (float)sqrt(bestD);
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    
    // Mini-batch update during testing as well
    model->count[best]++;
    double lr = 1.0 / (double)model->count[best];
    for (int f = 0; f < MAX_FEATURES; ++f) {
        model->centroid[best][f] += lr * (s->x[f] - model->centroid[best][f]);
    }
    
    return p;
}

/*
 * cleanup()
 *
 * Frees the memory allocated for the K-Means model and updates global memory usage.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the K-Means model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(kmeans_model_t)) {
            g_allocated_memory -= sizeof(kmeans_model_t);
        } else {
            g_allocated_memory = 0;
        }
        track_free(model_ptr, sizeof(kmeans_model_t));
    }
}

const algo_interface_t kmeans_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
