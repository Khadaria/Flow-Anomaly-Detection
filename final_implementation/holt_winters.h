/*
 * File: holt_winters.h
 * Purpose: Holt-Winters anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef HOLT_WINTERS_H
#define HOLT_WINTERS_H

#include "common.h"

/*
 * get_holt_winters_ops()
 *
 * Exposes the Holt-Winters operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Holt-Winters
 */
const algo_ops_t* get_holt_winters_ops(void);

#endif /* HOLT_WINTERS_H */
