#ifndef ALGO_INTERFACE_H
#define ALGO_INTERFACE_H

#include "../config.h"
#include <stddef.h>

/*
 * Abstract interface that every algorithm must implement.
 */
typedef struct {
    /* Descriptive name */
    const char *name;
    
    /* Initialize the algorithm model and return a pointer to the state */
    void* (*init)(const AlgorithmConfig *config, schema_t schema);
    
    /* Train the model on the given dataset */
    void (*train)(void *model, const Sample *samples, size_t count);
    
    /* Predict a single sample. Returns a Prediction struct. */
    Prediction (*predict)(void *model, const Sample *sample);
    
    /* Cleanup and free the model */
    void (*cleanup)(void *model);
} algo_interface_t;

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
