#ifndef METRICS_H
#define METRICS_H

#include "../config.h"

/*
 * compute_metrics()
 *   Computes various classification metrics given an array of predictions and true labels.
 *   Returns a populated Metrics struct.
 */
Metrics compute_metrics(Prediction *preds, Sample *samples, size_t count);

#endif /* METRICS_H */
