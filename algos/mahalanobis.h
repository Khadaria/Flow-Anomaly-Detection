/******************************************************************************
 * File: mahalanobis.h
 *
 * Purpose:
 * Header file for the Mahalanobis Distance anomaly detection algorithm.
 * Extends the Euclidean distance approach by taking into account the covariance
 * between features, allowing the model to detect anomalies that violate 
 * expected correlations in the data.
 ******************************************************************************/
#ifndef ALGO_MAHALANOBIS_H
#define ALGO_MAHALANOBIS_H

#include "algo_interface.h"

/*
 * algo_mahalanobis
 *
 * Exported interface object registering the Mahalanobis algorithm.
 */
extern const algo_interface_t algo_mahalanobis;

#endif /* ALGO_MAHALANOBIS_H */
