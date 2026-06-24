/*
 * File: mahalanobis.h
 * Purpose: Mahalanobis distance anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef MAHALANOBIS_H
#define MAHALANOBIS_H

#include "common.h"

/*
 * get_mahalanobis_ops()
 *
 * Exposes the Mahalanobis operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for Mahalanobis
 */
const algo_ops_t* get_mahalanobis_ops(void);

#endif /* MAHALANOBIS_H */
