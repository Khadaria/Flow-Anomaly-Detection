/*
 * File: manhattan.h
 * Purpose: Manhattan distance anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef MANHATTAN_H
#define MANHATTAN_H

#include "common.h"

/*
 * get_manhattan_ops()
 *
 * Exposes the Manhattan distance operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Manhattan
 */
const algo_ops_t* get_manhattan_ops(void);

#endif /* MANHATTAN_H */
