/*
 * File: metrics.c
 * Purpose: Implementation of metrics calculations.
 * Description: Logic to accumulate confusion matrix and compute derived metrics.
 * Dependencies: metrics.h, <stdio.h>
 */

#include "metrics.h"
#include <stdio.h>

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
void metrics_init(metrics_t* m)
{
    if (m)
    {
        m->tp = 0;
        m->fp = 0;
        m->tn = 0;
        m->fn = 0;
        m->precision = 0.0f;
        m->recall = 0.0f;
        m->f1_score = 0.0f;
    }
}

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
void metrics_update(metrics_t* m, int predicted_anomaly, int actual_anomaly)
{
    if (!m) return;

    if (predicted_anomaly && actual_anomaly)
        m->tp++;
    else if (predicted_anomaly && !actual_anomaly)
        m->fp++;
    else if (!predicted_anomaly && !actual_anomaly)
        m->tn++;
    else if (!predicted_anomaly && actual_anomaly)
        m->fn++;
}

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
void metrics_compute(metrics_t* m)
{
    if (!m) return;

    if (m->tp + m->fp > 0)
        m->precision = (float)m->tp / (float)(m->tp + m->fp);
    else
        m->precision = 0.0f;

    if (m->tp + m->fn > 0)
        m->recall = (float)m->tp / (float)(m->tp + m->fn);
    else
        m->recall = 0.0f;

    if (m->precision + m->recall > 0.0f)
        m->f1_score = 2.0f * (m->precision * m->recall) / (m->precision + m->recall);
    else
        m->f1_score = 0.0f;
}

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
void metrics_print(const metrics_t* m, const char* algo_name)
{
    if (!m || !algo_name) return;

    printf("[%s] TP:%llu FP:%llu TN:%llu FN:%llu | Prec:%.4f Rec:%.4f F1:%.4f\n",
           algo_name,
           (unsigned long long)m->tp,
           (unsigned long long)m->fp,
           (unsigned long long)m->tn,
           (unsigned long long)m->fn,
           m->precision,
           m->recall,
           m->f1_score);
}
