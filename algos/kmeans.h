/******************************************************************************
 * File: kmeans.h
 *
 * Purpose:
 * Header file for the Online K-Means anomaly detection algorithm.
 * Groups incoming data into 'K' clusters. Anomalies are detected by 
 * measuring the distance between a new sample and the nearest cluster centroid.
 ******************************************************************************/
#ifndef KMEANS_H
#define KMEANS_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

/*=========================================================
                Macros and Constants
=========================================================*/

// Maximum number of clusters supported statically.
#define KMEANS_MAX_CLUSTERS 16

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * kmeans_model_t
 *
 * State structure for the K-Means algorithm.
 *
 * Members:
 *   k         - Configured number of clusters.
 *   warmup    - Number of initial samples used to seed the clusters before switching to distance-based assignment.
 *   centroid  - 2D array storing the coordinates of each cluster centroid.
 *   count     - Array storing the number of samples assigned to each cluster.
 *   rows_seen - Total number of samples processed.
 */

typedef struct {
    int k;
    int warmup;
    
    double centroid[KMEANS_MAX_CLUSTERS][MAX_FEATURES];
    long count[KMEANS_MAX_CLUSTERS];
    
    long rows_seen;
    float threshold;
} kmeans_model_t;

/*
 * kmeans_algo
 *
 * Exported interface object registering the K-Means algorithm.
 */
extern const algo_interface_t kmeans_algo;

#endif
