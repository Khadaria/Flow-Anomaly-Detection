/******************************************************************************
 * File: algo_interface.h
 *
 * Purpose:
 * Defines the common polymorphic interface (`algo_interface_t`) that 
 * every anomaly detection algorithm must implement. This enables the
 * benchmarking suite to dynamically load, initialize, train, predict, 
 * and cleanup algorithms without knowing their internal state.
 ******************************************************************************/
#ifndef ALGO_INTERFACE_H
#define ALGO_INTERFACE_H

#include "../config.h"
#include <stddef.h>

/*=========================================================
                Algorithm Interface
=========================================================*/

/*
 * algo_interface_t
 *
 * Defines the function pointers required to integrate an algorithm
 * into the testing framework.
 *
 * Members:
 *   name    - Null-terminated string representing the algorithm's display name.
 *   init    - Factory function to allocate and configure the algorithm's state.
 *             Takes the global AlgorithmConfig and Dataset schema as arguments.
 *             Returns an opaque pointer (void*) to the algorithm instance.
 *   train   - Batch processing function to fit the model to historical data.
 *             Accepts the opaque model pointer, array of Samples, and sample count.
 *   predict - Online inference function. Takes a single Sample and returns
 *             a Prediction struct (raw anomaly score + binary classification).
 *   cleanup - Destructor to free any memory allocated during init() or train().
 */
typedef struct {
    const char *name;
    void* (*init)(const AlgorithmConfig *config, schema_t schema);
    void (*train)(void *model, const Sample *samples, size_t count);
    Prediction (*predict)(void *model, const Sample *sample);
    void (*cleanup)(void *model);
} algo_interface_t;

/*=========================================================
                Exported Algorithms
=========================================================*/

extern const algo_interface_t algo_euclidean;
extern const algo_interface_t algo_manhattan;
extern const algo_interface_t algo_mahalanobis;
extern const algo_interface_t algo_holt_winters;
extern const algo_interface_t algo_iforest;
extern const algo_interface_t copod_interface;
extern const algo_interface_t rrcf_interface;
extern const algo_interface_t page_hinkley_interface;
extern const algo_interface_t bloom_interface;
extern const algo_interface_t adwin_algo;
extern const algo_interface_t cusum_algo;
extern const algo_interface_t kmeans_algo;
extern const algo_interface_t reservoir_algo;
extern const algo_interface_t cms_algo;
extern const algo_interface_t ewma_algo;

#endif /* ALGO_INTERFACE_H */
