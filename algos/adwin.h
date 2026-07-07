#ifndef ADWIN_H
#define ADWIN_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#define ADWIN_MAX_WINDOW      512
#define ADWIN_MIN_WINDOW       16
#define ADWIN_MIN_SUBWINDOW     8
#define ADWIN_SPLIT_GROWTH      2
#define ADWIN_CONFIDENCE_NUM  4.0

typedef struct {
    double window[ADWIN_MAX_WINDOW];
    int    head;
    int    size;
    double delta;
    long   total_n;
    double last_score;
} adwin_model_t;

extern const algo_interface_t adwin_algo;

#endif
