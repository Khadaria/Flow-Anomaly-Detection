/*
 * File: common.h
 * Purpose: Centralized definitions and types for the anomaly detection framework.
 * Description: Contains framework-wide structures, type definitions, macros, and algorithm interfaces.
 * Dependencies: <stdint.h>
 */

#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>

/* Global Framework Constraints */
#define MAX_FEATURES        (1024U)
#define MAX_ALGOS           (32U)

/* Forward declaration for algorithm parameters */
typedef struct algo_params_t algo_params_t;

/*
 * algo_ops_t
 *
 * Unified interface required by every anomaly detection algorithm.
 */
typedef struct
{
    /*
     * init()
     *
     * Initializes the algorithm context.
     *
     * Parameters:
     *    feature_count - number of features per record
     *    params - configuration parameters
     *
     * Return:
     *    pointer to allocated context, or NULL on failure
     */
    void* (*init)(
        uint32_t feature_count,
        const algo_params_t* params);

    /*
     * detect()
     *
     * Streams a single record through the algorithm. 
     * Performs training up to window_size, then begins detection.
     *
     * Parameters:
     *    ctx - algorithm context
     *    features - float array of features
     *    feature_count - number of features
     *
     * Return:
     *    1 if anomaly detected, 0 if normal
     */
    int (*detect)(
        void* ctx,
        const float* features,
        uint32_t feature_count);

    /*
     * score()
     *
     * Retrieves the last computed anomaly score.
     *
     * Parameters:
     *    ctx - algorithm context
     *
     * Return:
     *    float representing anomaly score
     */
    float (*score)(
        void* ctx);

    /*
     * model_bytes()
     *
     * Returns the exact memory footprint of the algorithm context.
     *
     * Parameters:
     *    ctx - algorithm context
     *
     * Return:
     *    uint32_t representing byte count
     */
    uint32_t (*model_bytes)(
        void* ctx);

    /*
     * destroy()
     *
     * Cleans up and frees algorithm context.
     *
     * Parameters:
     *    ctx - algorithm context
     *
     * Return:
     *    None
     */
    void (*destroy)(
        void* ctx);

} algo_ops_t;

#endif /* COMMON_H */
