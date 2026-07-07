#ifndef DATASET_LOADER_H
#define DATASET_LOADER_H

#include "../config.h"

/*
 * load_dataset()
 *   Parses the CSV file, identifies the schema, and extracts the feature vectors.
 *   Returns a Dataset structure. If loading fails, Dataset.samples will be NULL.
 */
Dataset load_dataset(const char *filepath, size_t num_features);

/*
 * free_dataset()
 *   Frees memory allocated for the dataset.
 */
void free_dataset(Dataset *dataset);

#endif /* DATASET_LOADER_H */
