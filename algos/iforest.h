/******************************************************************************
 * File: iforest.h
 *
 * Purpose:
 * Header file for the Isolation Forest (iForest) algorithm.
 * iForest is an ensemble learning method that detects anomalies by isolating 
 * observations using random decision trees. Anomalies are isolated closer 
 * to the root of the tree, resulting in shorter path lengths.
 ******************************************************************************/
#ifndef ALGO_IFOREST_H
#define ALGO_IFOREST_H

#include "algo_interface.h"

/*
 * algo_iforest
 *
 * Exported interface object registering the Isolation Forest algorithm.
 */
extern const algo_interface_t algo_iforest;

#endif /* ALGO_IFOREST_H */
