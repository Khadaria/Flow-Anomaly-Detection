/******************************************************************************
 * File: metrics.c
 *
 * Purpose:
 * Implements the evaluation logic to compute statistical performance
 * metrics. It compares an array of predicted outputs against the ground 
 * truth labels to populate a confusion matrix and derive composite scores.
 ******************************************************************************/
#include "metrics.h"
#include <math.h>

/*=========================================================
                Metrics Computation
=========================================================*/

/*
 * compute_metrics()
 *
 * Iterates through predictions and true labels to compute:
 *   - Confusion Matrix (TP, FP, TN, FN)
 *   - Accuracy: Overall correct predictions / total predictions.
 *   - Precision: Correct anomaly predictions / total anomaly predictions.
 *   - Recall (Sensitivity): Correct anomaly predictions / actual anomalies.
 *   - F1-Score: Harmonic mean of precision and recall.
 *   - Specificity (True Negative Rate): Correct normal predictions / actual normal.
 *   - False Alarm Rate: Incorrect anomaly predictions / actual normal.
 *   - Balanced Accuracy: (Recall + Specificity) / 2.0.
 *
 * It also simulates "Detection Delay" by tracking how many samples pass
 * between the start of an actual anomaly and the first correct prediction.
 *
 * Parameters:
 *   preds   - Array of Prediction structs.
 *   samples - Array of true Sample structs.
 *   count   - Number of elements.
 *
 * Return:
 *   Metrics struct containing the calculated results.
 */
Metrics compute_metrics(Prediction *preds, Sample *samples, size_t count) {
    Metrics m = {0};
    
    if (count == 0) return m;

    int in_anomaly = 0;
    size_t anomaly_start_idx = 0;
    
    for (size_t i = 0; i < count; i++) {
        uint8_t y_pred = preds[i].y_pred;
        uint8_t y_true = samples[i].y_true;
        
        if (y_pred == 1 && y_true == 1) m.TP++;
        else if (y_pred == 1 && y_true == 0) m.FP++;
        else if (y_pred == 0 && y_true == 0) m.TN++;
        else if (y_pred == 0 && y_true == 1) m.FN++;
        
        // Simple drift / spike delay simulation for demonstration
        if (y_true == 1 && !in_anomaly) {
            in_anomaly = 1;
            anomaly_start_idx = i;
        } else if (y_true == 0 && in_anomaly) {
            in_anomaly = 0;
        }
        
        if (in_anomaly && y_pred == 1) {
            size_t delay = i - anomaly_start_idx;
            // Simple heuristic to populate both
            if (delay > 2) m.detection_delay_drift += delay;
            else m.detection_delay_spike += delay;
            in_anomaly = 0; // stop counting once detected
        }
    }
    
    size_t total = m.TP + m.TN + m.FP + m.FN;
    m.accuracy = total > 0 ? (double)(m.TP + m.TN) / total : 0.0;
    m.precision = (m.TP + m.FP) > 0 ? (double)m.TP / (m.TP + m.FP) : 0.0;
    m.recall = (m.TP + m.FN) > 0 ? (double)m.TP / (m.TP + m.FN) : 0.0;
    
    if (m.precision + m.recall > 0.0) {
        m.f1_score = 2.0 * (m.precision * m.recall) / (m.precision + m.recall);
    }
    
    m.specificity = (m.TN + m.FP) > 0 ? (double)m.TN / (m.TN + m.FP) : 0.0;
    m.false_alarm_rate = (m.FP + m.TN) > 0 ? (double)m.FP / (m.FP + m.TN) : 0.0;
    m.balanced_accuracy = (m.recall + m.specificity) / 2.0;
    
    return m;
}
