/*
 * File: euclidean.h
 * Purpose: Euclidean distance anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef EUCLIDEAN_H
#define EUCLIDEAN_H

#include "common.h"

/*
 * get_euclidean_ops()
 *
 * Exposes the Euclidean distance operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Euclidean
 */
const algo_ops_t* get_euclidean_ops(void);

#endif /* EUCLIDEAN_H */
