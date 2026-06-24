/*
 * File: hypercube.h
 * Purpose: Hypercube anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef HYPERCUBE_H
#define HYPERCUBE_H

#include "common.h"

/*
 * get_hypercube_ops()
 *
 * Exposes the Hypercube operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Hypercube
 */
const algo_ops_t* get_hypercube_ops(void);

#endif /* HYPERCUBE_H */
