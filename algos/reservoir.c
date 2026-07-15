/******************************************************************************
 * File: reservoir.c
 *
 * Purpose:
 * Implements Reservoir Sampling for anomaly detection.
 * Maintains an online running sum and sum of squares for each feature 
 * within the sampled reservoir. The anomaly score for a new sample is 
 * defined as the maximum Z-score (standardized deviation from the mean) 
 * across all features, updated continuously.
 ******************************************************************************/
#include "reservoir.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * rand_below()
 *
 * Generates an unbiased random 32-bit integer in the range [0, n).
 *
 * Parameters:
 *   n - The upper bound (exclusive).
 *
 * Return:
 *   Random integer modulo n.
 */
static uint32_t rand_below(uint32_t n) {
    if (n == 0) return 0;
    uint32_t limit = (RAND_MAX / n) * n;
    uint32_t r;
    do {
        r = (uint32_t)rand();
    } while (r >= limit);
    return r % n;
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the Reservoir model. Sets up the configured 
 * reservoir capacity (k) and zeroes out the tracking statistics.
 *
 * Parameters:
 *   config - Hyperparameters (k).
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated reservoir_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    reservoir_model_t *model = (reservoir_model_t*)track_malloc(sizeof(reservoir_model_t));
    if (model) {
        model->k = config ? config->reservoir.k : 100;
        model->threshold = config ? config->reservoir.threshold : 1.0f;
        if (model->k < 1) model->k = 1;
        if (model->k > RESERVOIR_MAX_SIZE) model->k = RESERVOIR_MAX_SIZE;
        
        for (int i = 0; i < MAX_FEATURES; i++) {
            model->res_len[i] = 0;
            model->count_seen[i] = 0;
            model->run_sum[i] = 0.0;
            model->run_sumsq[i] = 0.0;
        }
    }
    return model;
}

/*
 * update_model()
 *
 * Implements Algorithm R for each feature in the incoming sample.
 * If the reservoir is not full, the value is appended. If full, a random 
 * index is chosen based on the total elements seen. If the index falls 
 * within the reservoir capacity, the old value is replaced. 
 * Also maintains the running sum and sum of squares for the active reservoir.
 *
 * Parameters:
 *   model - Pointer to the internal model state.
 *   s     - Incoming sample to incorporate.
 *
 * Return:
 *   None
 */
static void update_model(reservoir_model_t *model, const Sample *s) {
    for (int fidx = 0; fidx < MAX_FEATURES; fidx++) {
        double v = s->x[fidx];
        int rl = model->res_len[fidx];
        
        model->count_seen[fidx]++;
        if (rl < model->k) {
            model->reservoirs[fidx][rl] = v;
            model->res_len[fidx] = rl + 1;
            model->run_sum[fidx] += v;
            model->run_sumsq[fidx] += v * v;
        } else {
            uint32_t j = rand_below((uint32_t)model->count_seen[fidx]);
            if (j < (uint32_t)model->k) {
                double old = model->reservoirs[fidx][j];
                model->run_sum[fidx] += v - old;
                model->run_sumsq[fidx] += v * v - old * old;
                model->reservoirs[fidx][j] = v;
            }
        }
    }
}

/*
 * train()
 *
 * Processes historical data to populate the initial reservoir states.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Reservoir model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    reservoir_model_t *model = (reservoir_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

/*
 * predict()
 *
 * Evaluates a new sample by computing the Z-score for each feature against 
 * the sampled distribution maintained in the reservoir. The final anomaly 
 * score is the maximum Z-score across all features. Then, updates the 
 * reservoir inline with the new sample.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Reservoir model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct containing the max Z-score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    reservoir_model_t *model = (reservoir_model_t*)model_ptr;
    double max_z = 0.0;
    
    for (int fidx = 0; fidx < MAX_FEATURES; fidx++) {
        int rl = model->res_len[fidx];
        double v = s->x[fidx];
        
        if (rl >= 2) {
            double mu = model->run_sum[fidx] / rl;
            double var = model->run_sumsq[fidx] / rl - mu * mu;
            if (var > 1e-12) {
                double sd = sqrt(var);
                double z = fabs(v - mu) / sd;
                if (z > max_z) max_z = z;
            }
        }
    }
    
    p.score = (float)max_z;
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    
    // Online update
    update_model(model, s);
    
    return p;
}

/*
 * cleanup()
 *
 * Frees the memory allocated for the Reservoir model.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the Reservoir model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(reservoir_model_t)) {
            g_allocated_memory -= sizeof(reservoir_model_t);
        } else {
            g_allocated_memory = 0;
        }
        track_free(model_ptr, sizeof(reservoir_model_t));
    }
}

const algo_interface_t reservoir_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
