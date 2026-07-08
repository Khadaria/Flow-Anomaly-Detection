/******************************************************************************
 * File: adwin.h
 *
 * Purpose:
 * Header file for the ADWIN (Adaptive Windowing) algorithm.
 * ADWIN is a concept drift detector that dynamically adjusts a sliding
 * window of data, comparing the means of sub-windows to detect statistically
 * significant changes in the data stream.
 ******************************************************************************/
#ifndef ADWIN_H
#define ADWIN_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

/*=========================================================
                Macros and Constants
=========================================================*/

// Maximum size of the internal sliding window.
#define ADWIN_MAX_WINDOW      512

// Minimum size of the sliding window required before drift tests begin.
#define ADWIN_MIN_WINDOW       16

// Minimum size of a sub-window split for valid statistical testing.
#define ADWIN_MIN_SUBWINDOW     8

// Multiplier used to step through potential split points to save CPU cycles.
#define ADWIN_SPLIT_GROWTH      2

// Constant factor applied inside the Hoeffding bound calculation.
#define ADWIN_CONFIDENCE_NUM  4.0

/*=========================================================
                Algorithm State
=========================================================*/

/*
 * adwin_model_t
 *
 * Internal state for the ADWIN model.
 *
 * Members:
 *   window     - Circular buffer storing the mean feature values of samples.
 *   head       - Current write index in the circular buffer.
 *   size       - Current number of active elements in the window.
 *   delta      - User-configured confidence threshold (strictness).
 *   total_n    - Cumulative number of samples observed since initialization.
 *   last_score - The highest drift ratio calculated in the most recent update.
 */

typedef struct {
    double window[ADWIN_MAX_WINDOW];
    int    head;
    int    size;
    double delta;
    long   total_n;
    double last_score;
    float threshold;
} adwin_model_t;

/*
 * adwin_algo
 *
 * Standard interface object exporting the ADWIN implementation to the framework.
 */
extern const algo_interface_t adwin_algo;

#endif
