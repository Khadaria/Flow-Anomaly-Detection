/*
 * File: metrics.h
 * Purpose: Unified structure and logic for calculating classification metrics.
 * Description: Stores TP, FP, TN, FN and calculates Precision, Recall, F1.
 * Dependencies: <stdint.h>
 */

#ifndef METRICS_H
#define METRICS_H

#include <stdint.h>

/*
 * metrics_t
 *
 * Structure holding the confusion matrix and computed scores.
 */
typedef struct
{
    uint64_t tp;
    uint64_t fp;
    uint64_t tn;
    uint64_t fn;

    float precision;
    float recall;
    float f1_score;

} metrics_t;

/*
 * metrics_init()
 *
 * Initializes a metrics structure to zero.
 *
 * Parameters:
 *    m - pointer to metrics structure
 *
 * Return:
 *    None
 */
void metrics_init(metrics_t* m);

/*
 * metrics_update()
 *
 * Updates the confusion matrix with a new prediction vs actual label.
 *
 * Parameters:
 *    m - pointer to metrics structure
 *    predicted_anomaly - 1 if predicted as anomaly, 0 otherwise
 *    actual_anomaly - 1 if actual anomaly, 0 otherwise
 *
 * Return:
 *    None
 */
void metrics_update(metrics_t* m, int predicted_anomaly, int actual_anomaly);

/*
 * metrics_compute()
 *
 * Computes precision, recall, and F1 score based on current TP/FP/TN/FN.
 *
 * Parameters:
 *    m - pointer to metrics structure
 *
 * Return:
 *    None
 */
void metrics_compute(metrics_t* m);

/*
 * metrics_print()
 *
 * Prints the current metrics to standard output.
 *
 * Parameters:
 *    m - pointer to metrics structure
 *    algo_name - name of the algorithm to prefix
 *
 * Return:
 *    None
 */
void metrics_print(const metrics_t* m, const char* algo_name);

#endif /* METRICS_H */
