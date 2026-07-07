/******************************************************************************
 * File: manhattan.h
 *
 * Purpose:
 * Header file for the Manhattan Distance (L1 Norm) anomaly detection algorithm.
 * Provides a robust geometric baseline that measures the absolute differences 
 * across all features between a new sample and the distribution centroid.
 ******************************************************************************/
#ifndef ALGO_MANHATTAN_H
#define ALGO_MANHATTAN_H

#include "algo_interface.h"

/*
 * algo_manhattan
 *
 * Exported interface object registering the Manhattan distance algorithm.
 */
extern const algo_interface_t algo_manhattan;

#endif /* ALGO_MANHATTAN_H */
