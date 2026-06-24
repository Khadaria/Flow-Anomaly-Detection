/*
 * File: config.c
 * Purpose: Implementation of configuration utilities.
 * Description: Initializes parameters safely, enforcing defaults.
 * Dependencies: config.h
 */

#include "config.h"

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
void config_init_defaults(struct algo_params_t* params)
{
    if (params)
    {
        params->window_size = DEFAULT_WINDOW_SIZE;
        params->threshold = DEFAULT_THRESHOLD;
        params->learning_rate = DEFAULT_LEARNING_RATE;
        params->random_seed = DEFAULT_RANDOM_SEED;
        params->max_memory = DEFAULT_MAX_MEMORY;
    }
}
