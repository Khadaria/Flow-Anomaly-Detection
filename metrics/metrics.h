/******************************************************************************
 * File: metrics.h
 *
 * Purpose:
 * Defines the public interface for evaluating algorithm performance.
 * Given ground truth labels and model predictions, it computes standard
 * statistical metrics (Accuracy, Precision, Recall, F1-Score, etc.) as
 * well as anomaly-specific metrics like detection delay.
 ******************************************************************************/
#ifndef METRICS_H
#define METRICS_H

#include "../config.h"

/*
 * compute_metrics()
 *
 * Calculates a comprehensive suite of evaluation metrics based on the
 * predicted scores versus the ground truth samples.
 *
 * It computes the confusion matrix (TP, FP, TN, FN) and uses it to
 * derive Precision, Recall, F1-Score, Specificity, False Alarm Rate,
 * and Balanced Accuracy. It also simulates tracking the delay between
 * the onset of an anomaly and its successful detection.
 *
 * Parameters:
 *   preds   - Array of Prediction structs output by the model.
 *   samples - Array of true Sample structs containing ground truth labels.
 *   count   - Number of elements in the arrays.
 *
 * Return:
 *   A populated Metrics structure.
 */
Metrics compute_metrics(Prediction *preds, Sample *samples, size_t count);

#endif /* METRICS_H */
