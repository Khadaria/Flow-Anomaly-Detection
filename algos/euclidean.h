/******************************************************************************
 * File: euclidean.h
 *
 * Purpose:
 * Header file for the Euclidean Distance anomaly detection algorithm.
 * Defines the public interface for a baseline geometric model that computes
 * anomalies based on the standard L2 distance from a learned centroid.
 ******************************************************************************/
#ifndef ALGO_EUCLIDEAN_H
#define ALGO_EUCLIDEAN_H

#include "algo_interface.h"

/*
 * algo_euclidean
 *
 * Exported interface object registering the Euclidean algorithm.
 */
extern const algo_interface_t algo_euclidean;

#endif /* ALGO_EUCLIDEAN_H */
