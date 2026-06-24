/*
 * File: metrics_db.h
 * Purpose: Centralized persistence layer for metrics.
 * Description: Stores and exports metric objects.
 * Dependencies: common.h
 */

#ifndef METRICS_DB_H
#define METRICS_DB_H

#include "common.h"
#include <stdint.h>

/*
 * algo_metrics_t
 *
 * Defines the schema for the metrics database.
 */
typedef struct
{
    char algo_name[64];

    uint64_t tp;
    uint64_t fp;
    uint64_t tn;
    uint64_t fn;

    float precision;
    float recall;
    float f1_score;

    uint32_t model_memory;
    uint64_t rows_processed;

} algo_metrics_t;

/*
 * metrics_db_init()
 *
 * Initializes the metrics database.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void metrics_db_init(void);

/*
 * metrics_db_add()
 *
 * Adds or updates a metrics entry for a given algorithm.
 *
 * Parameters:
 *    metrics - pointer to the filled structure
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_add(const algo_metrics_t* metrics);

/*
 * metrics_db_save_csv()
 *
 * Exports the metrics database to a CSV file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_save_csv(const char* filepath);

/*
 * metrics_db_save_json()
 *
 * Exports the metrics database to a JSON file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_save_json(const char* filepath);

#endif /* METRICS_DB_H */
