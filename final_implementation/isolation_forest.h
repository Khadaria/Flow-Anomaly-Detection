/*
 * File: isolation_forest.h
 * Purpose: Isolation Forest anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef ISOLATION_FOREST_H
#define ISOLATION_FOREST_H

#include "common.h"

/*
 * get_isolation_forest_ops()
 *
 * Exposes the Isolation Forest operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Isolation Forest
 */
const algo_ops_t* get_isolation_forest_ops(void);

#endif /* ISOLATION_FOREST_H */
