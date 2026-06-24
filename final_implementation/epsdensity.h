/*
 * File: epsdensity.h
 * Purpose: Epsilon density anomaly detection algorithm.
 * Description: Integrates into the algo_ops_t unified framework.
 * Dependencies: common.h
 */

#ifndef EPSDENSITY_H
#define EPSDENSITY_H

#include "common.h"

/*
 * get_epsdensity_ops()
 *
 * Exposes the Epsilon Density operations.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    pointer to the algo_ops_t struct for EpsDensity
 */
const algo_ops_t* get_epsdensity_ops(void);

#endif /* EPSDENSITY_H */
