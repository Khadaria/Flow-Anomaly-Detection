/*
 * File: algo_metadata_db.h
 * Purpose: Centralized database for algorithm runtime properties.
 * Description: Stores hyperparameters, data dimensionality, and usage statistics.
 * Dependencies: common.h
 */

#ifndef ALGO_METADATA_DB_H
#define ALGO_METADATA_DB_H

#include "common.h"
#include <stdint.h>

/*
 * algo_metadata_t
 *
 * Stores metadata and parameters per algorithm.
 */
typedef struct
{
    char algo_name[64];

    uint32_t feature_count;
    uint32_t rows_processed;
    uint64_t anomalies_detected;

    float threshold;
    uint32_t window_size;
    double average_score;
    uint32_t model_memory;

} algo_metadata_t;

/*
 * metadata_init()
 *
 * Initializes the metadata database.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void metadata_init(void);

/*
 * metadata_add()
 *
 * Adds or updates metadata for an algorithm.
 *
 * Parameters:
 *    meta - pointer to the filled structure
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_add(const algo_metadata_t* meta);

/*
 * metadata_save_csv()
 *
 * Exports metadata to a CSV file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_save_csv(const char* filepath);

/*
 * metadata_save_json()
 *
 * Exports metadata to a JSON file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_save_json(const char* filepath);

#endif /* ALGO_METADATA_DB_H */
