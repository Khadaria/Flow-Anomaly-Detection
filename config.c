/******************************************************************************
 * File: config.c
 *
 * Purpose:
 * Provides minimal configuration runtime support, such as legacy parameter
 * fallback functions. Most configuration in this framework is static or
 * provided dynamically via AlgorithmConfig structures.
 ******************************************************************************/
#include "config.h"

/* config.c is currently empty, but can be used for any default global state if needed in the future */

/*=========================================================
                Legacy Parameter Handling
=========================================================*/

/*
 * param_get()
 *
 * Retrieves a parameter value for legacy algorithms that relied on
 * dynamic string-based parameter lists. Currently acts as a dummy
 * fallback that always returns the default value.
 *
 * Parameters:
 *   p   - Pointer to a legacy parameter context (unused).
 *   key - The parameter key/name being requested (unused).
 *   def - The default value to return if the key is not found.
 *
 * Return:
 *   The provided default value `def`.
 */
float param_get(const void *p, const char *key, float def) {
    (void)p;
    (void)key;
    return def;
}
