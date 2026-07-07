/******************************************************************************
 * File: mahalanobis.c
 *
 * Purpose:
 * Implements the Mahalanobis Distance anomaly detection algorithm.
 * Calculates the mean feature vector and the covariance matrix of the 
 * historical data, then computes the inverse covariance matrix. The anomaly 
 * score is the Mahalanobis distance from a new sample to the distribution 
 * centroid. Falls back to a diagonal covariance matrix if the full matrix 
 * is non-invertible (singular).
 ******************************************************************************/
#include "mahalanobis.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

/*=========================================================
                Macros and Constants
=========================================================*/

// Small epsilon value to check for zero-variance or singular matrices
#define MAHAL_EPS 1e-6f

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * mahalanobis_model_t
 *
 * Internal state for the Mahalanobis Distance model.
 *
 * Members:
 *   mu           - Array storing the centroid (mean) for each feature.
 *   S_inv        - The inverse covariance matrix (or diagonal inverse variances).
 *   num_features - Number of active features in the dataset.
 *   is_diagonal  - Flag indicating if the matrix was non-invertible and forced to diagonal.
 *   eps          - Epsilon value for singularity and divide-by-zero checks.
 *   threshold    - Mahalanobis distance score threshold for anomalies.
 */
typedef struct {
    float mu[MAX_FEATURES];
    float S_inv[MAX_FEATURES][MAX_FEATURES];
    size_t num_features;
    bool is_diagonal;
    float eps;
    float threshold;
} mahalanobis_model_t;

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * invert_matrix()
 *
 * Performs matrix inversion using Gauss-Jordan elimination with partial 
 * pivoting. This is used to compute the inverse covariance matrix.
 *
 * Parameters:
 *   mat - The matrix to invert (modified in-place to the inverted result).
 *   n   - Dimension of the square matrix.
 *   eps - Epsilon for checking singular pivots.
 *
 * Return:
 *   true if the matrix was successfully inverted; false if it is singular.
 */
static bool invert_matrix(float mat[MAX_FEATURES][MAX_FEATURES], size_t n, float eps) {
    float inv[MAX_FEATURES][MAX_FEATURES] = {0};
    
    for (size_t i = 0; i < n; i++) {
        inv[i][i] = 1.0f;
    }
    
    for (size_t i = 0; i < n; i++) {
        float pivot = mat[i][i];
        if (fabsf(pivot) < eps) {
            bool swapped = false;
            for (size_t k = i + 1; k < n; k++) {
                if (fabsf(mat[k][i]) >= eps) {
                    for (size_t j = 0; j < n; j++) {
                        float temp = mat[i][j];
                        mat[i][j] = mat[k][j];
                        mat[k][j] = temp;
                        
                        temp = inv[i][j];
                        inv[i][j] = inv[k][j];
                        inv[k][j] = temp;
                    }
                    pivot = mat[i][i];
                    swapped = true;
                    break;
                }
            }
            if (!swapped) return false;
        }
        
        for (size_t j = 0; j < n; j++) {
            mat[i][j] /= pivot;
            inv[i][j] /= pivot;
        }
        
        for (size_t k = 0; k < n; k++) {
            if (k != i) {
                float factor = mat[k][i];
                for (size_t j = 0; j < n; j++) {
                    mat[k][j] -= factor * mat[i][j];
                    inv[k][j] -= factor * inv[i][j];
                }
            }
        }
    }
    
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            mat[i][j] = inv[i][j];
        }
    }
    return true;
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the Mahalanobis model state, setting up 
 * hyperparameters and zeroing the mean vector and inverse covariance matrix.
 *
 * Parameters:
 *   config - Hyperparameters (eps, threshold).
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated mahalanobis_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    mahalanobis_model_t *model = (mahalanobis_model_t*)track_malloc(sizeof(mahalanobis_model_t));
    if (model) {
        for (size_t j = 0; j < MAX_FEATURES; j++) {
            model->mu[j] = 0.0f;
            for (size_t k = 0; k < MAX_FEATURES; k++) {
                model->S_inv[j][k] = 0.0f;
            }
        }
        model->num_features = 0;
        model->is_diagonal = false;
        model->eps = config ? config->mahalanobis.eps : MAHAL_EPS;
        if (model->eps <= 0.0f) model->eps = MAHAL_EPS;
        model->threshold = config ? config->mahalanobis.threshold : 1.5f;
    }
    return model;
}

/*
 * train()
 *
 * Trains the Mahalanobis model on historical data.
 * 1. Computes the centroid (mean of all features).
 * 2. Computes the full covariance matrix.
 * 3. Attempts to invert the covariance matrix.
 * 4. If inversion fails (singular matrix due to collinear or zero-variance 
 *    features), it falls back to a diagonal covariance matrix (equivalent 
 *    to standardized Euclidean distance).
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Mahalanobis model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count <= 1) return;
    
    mahalanobis_model_t *model = (mahalanobis_model_t*)model_ptr;
    size_t d = MAX_FEATURES;
    model->num_features = d;
    
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < d; j++) {
            model->mu[j] += samples[i].x[j];
        }
    }
    for (size_t j = 0; j < d; j++) {
        model->mu[j] /= (float)count;
    }
    
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < d; j++) {
            for (size_t k = 0; k < d; k++) {
                float diff_j = samples[i].x[j] - model->mu[j];
                float diff_k = samples[i].x[k] - model->mu[k];
                model->S_inv[j][k] += (diff_j * diff_k);
            }
        }
    }
    for (size_t j = 0; j < d; j++) {
        for (size_t k = 0; k < d; k++) {
            model->S_inv[j][k] /= (float)(count - 1);
        }
    }
    
    if (!invert_matrix(model->S_inv, d, model->eps)) {
        model->is_diagonal = true;
        for (size_t j = 0; j < d; j++) {
            for (size_t k = 0; k < d; k++) {
                model->S_inv[j][k] = 0.0f;
            }
        }
        for (size_t i = 0; i < count; i++) {
            for (size_t j = 0; j < d; j++) {
                float diff = samples[i].x[j] - model->mu[j];
                model->S_inv[j][j] += (diff * diff);
            }
        }
        for (size_t j = 0; j < d; j++) {
            float var = model->S_inv[j][j] / (float)(count - 1);
            if (var < model->eps) var = model->eps;
            model->S_inv[j][j] = 1.0f / var;
        }
    }
}

/*
 * predict()
 *
 * Computes the Mahalanobis distance from a new sample to the established
 * centroid, using the learned inverse covariance matrix.
 * Equation: D = sqrt( (x - mu)^T * S_inv * (x - mu) )
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Mahalanobis model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct containing the distance as the anomaly score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    mahalanobis_model_t *m = (mahalanobis_model_t*)model_ptr;
    size_t d = m->num_features;
    float diff[MAX_FEATURES] = {0};
    
    for (size_t j = 0; j < d; j++) {
        diff[j] = s->x[j] - m->mu[j];
    }
    
    float sum = 0.0f;
    if (m->is_diagonal) {
        for (size_t j = 0; j < d; j++) {
            sum += diff[j] * diff[j] * m->S_inv[j][j];
        }
    } else {
        for (size_t j = 0; j < d; j++) {
            float tmp = 0.0f;
            for (size_t k = 0; k < d; k++) {
                tmp += diff[k] * m->S_inv[k][j];
            }
            sum += tmp * diff[j];
        }
    }
    
    if (sum < 0.0f) sum = 0.0f;
    p.score = sqrtf(sum);
    p.y_pred = (p.score > m->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Deallocates the Mahalanobis model state.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Mahalanobis model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(mahalanobis_model_t));
    }
}

const algo_interface_t algo_mahalanobis = {
    .name = "Mahalanobis",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
