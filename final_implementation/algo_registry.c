/*
 * File: algo_registry.c
 * Purpose: Global registry implementation for algorithms.
 * Description: Implements registration and retrieval of algorithm operations.
 * Dependencies: algo_registry.h, string.h, stddef.h
 */

#include "algo_registry.h"
#include <string.h>
#include <stddef.h>

static algo_registry_entry_t g_registry[MAX_ALGOS];
static uint32_t g_registry_count = 0;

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
void init_registry(void)
{
    g_registry_count = 0;
    for (uint32_t i = 0; i < MAX_ALGOS; i++)
    {
        g_registry[i].algo_name = NULL;
    }
}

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
int register_algo(const char* name, const algo_ops_t* ops)
{
    if (name == NULL || ops == NULL) return 0;
    if (g_registry_count >= MAX_ALGOS) return 0;

    g_registry[g_registry_count].algo_name = name;
    g_registry[g_registry_count].ops = *ops;
    g_registry_count++;
    return 1;
}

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
const algo_ops_t* get_algo(const char* name)
{
    if (name == NULL) return NULL;

    for (uint32_t i = 0; i < g_registry_count; i++)
    {
        if (g_registry[i].algo_name && strcmp(g_registry[i].algo_name, name) == 0)
        {
            return &g_registry[i].ops;
        }
    }
    return NULL;
}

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
const algo_registry_entry_t* get_registered_algos(uint32_t* count_out)
{
    if (count_out) *count_out = g_registry_count;
    return g_registry;
}
