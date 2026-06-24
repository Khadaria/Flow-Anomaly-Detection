/*
 * File: algo_registry.h
 * Purpose: Global registry for anomaly detection algorithms.
 * Description: Stores algorithms and provides retrieval API.
 * Dependencies: common.h
 */

#ifndef ALGO_REGISTRY_H
#define ALGO_REGISTRY_H

#include "common.h"

/*
 * algo_registry_entry_t
 *
 * Maps a string identifier to an algorithm's operation set.
 */
typedef struct
{
    const char* algo_name;
    algo_ops_t ops;
} algo_registry_entry_t;

/*
 * register_algo()
 *
 * Registers an algorithm into the global registry.
 *
 * Parameters:
 *    name - identifier string for the algorithm
 *    ops - pointer to the filled operations struct
 *
 * Return:
 *    1 on success, 0 on failure
 */
int register_algo(const char* name, const algo_ops_t* ops);

/*
 * get_algo()
 *
 * Retrieves an algorithm's operations by name.
 *
 * Parameters:
 *    name - identifier string for the algorithm
 *
 * Return:
 *    pointer to the operations struct, or NULL if not found
 */
const algo_ops_t* get_algo(const char* name);

/*
 * get_registered_algos()
 *
 * Returns the list of registered algorithms and their count.
 *
 * Parameters:
 *    count_out - pointer to store the number of algorithms
 *
 * Return:
 *    pointer to the array of registry entries
 */
const algo_registry_entry_t* get_registered_algos(uint32_t* count_out);

/*
 * init_registry()
 *
 * Initializes the registry data structures.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void init_registry(void);

#endif /* ALGO_REGISTRY_H */
