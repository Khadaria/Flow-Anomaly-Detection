/******************************************************************************
 * File: dataset_loader.h
 *
 * Purpose:
 * Provides the API for loading and parsing CSV-based network flow and 
 * time-series datasets into memory. Handles schema detection and feature
 * normalization to a unified internal representation.
 ******************************************************************************/
#ifndef DATASET_LOADER_H
#define DATASET_LOADER_H

#include "../config.h"

/*
 * load_dataset()
 *
 * Parses a CSV file, automatically identifies the schema (FLOW vs TIMESERIES)
 * based on the headers, and extracts the feature vectors into a contiguous
 * block of memory. Missing or malformed data is coalesced to 0.0.
 *
 * Parameters:
 *   filepath     - Path to the CSV dataset file.
 *   num_features - Number of features to map (e.g., 8 or 12).
 *
 * Return:
 *   Dataset structure containing dynamically allocated Sample array.
 *   If loading fails, Dataset.samples will be NULL.
 */
Dataset load_dataset(const char *filepath, size_t num_features);

/*
 * free_dataset()
 *
 * Frees memory allocated for the dataset during load_dataset().
 *
 * Parameters:
 *   dataset - Pointer to the Dataset struct to free.
 *
 * Return:
 *   None
 */
void free_dataset(Dataset *dataset);

#endif /* DATASET_LOADER_H */
