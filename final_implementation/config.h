/*
 * File: config.h
 * Purpose: Centralized configuration parameters for algorithms.
 * Description: Defines the unified parameter structure and default values.
 * Dependencies: <stdint.h>
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

#define DEFAULT_WINDOW_SIZE    (100U)
#define DEFAULT_THRESHOLD      (3.0f)
#define DEFAULT_LEARNING_RATE  (0.1f)
#define DEFAULT_RANDOM_SEED    (101010U)
#define DEFAULT_MAX_MEMORY     (1048576U) /* 1 MB */

/*
 * algo_params_t
 *
 * Unified configuration structure passed to every algorithm upon initialization.
 */
struct algo_params_t
{
    uint32_t window_size;
    float threshold;
    float learning_rate;
    uint32_t random_seed;
    uint32_t max_memory;
};

/*
 * config_init_defaults()
 *
 * Initializes a parameters structure with default macro values.
 *
 * Parameters:
 *    params - pointer to the config structure
 *
 * Return:
 *    None
 */
void config_init_defaults(struct algo_params_t* params);

#endif /* CONFIG_H */
