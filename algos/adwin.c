#include "adwin.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

static double adwin_get_at(const adwin_model_t *a, int idx) {
    return a->window[(a->head + idx) % ADWIN_MAX_WINDOW];
}

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    adwin_model_t *model = (adwin_model_t*)malloc(sizeof(adwin_model_t));
    if (model) {
        g_allocated_memory += sizeof(adwin_model_t);
        model->head = 0;
        model->size = 0;
        model->total_n = 0;
        model->last_score = 0.0;
        model->delta = config ? config->adwin.delta : 0.002;
    }
    return model;
}

static void update_model(adwin_model_t *model, const Sample *s) {
    double sum = 0.0;
    for (int i = 0; i < MAX_FEATURES; i++) {
        sum += s->x[i];
    }
    double mean_feat = sum / MAX_FEATURES;

    model->total_n++;
    model->last_score = 0.0;

    if (model->size < ADWIN_MAX_WINDOW) {
        int pos = (model->head + model->size) % ADWIN_MAX_WINDOW;
        model->window[pos] = mean_feat;
        model->size++;
    } else {
        model->window[model->head] = mean_feat;
        model->head = (model->head + 1) % ADWIN_MAX_WINDOW;
    }

    if (model->size < ADWIN_MIN_WINDOW) return;

    double total_sum = 0.0;
    for (int i = 0; i < model->size; i++) {
        total_sum += adwin_get_at(model, i);
    }

    for (int k = ADWIN_MIN_SUBWINDOW; k < model->size - ADWIN_MIN_SUBWINDOW; k *= ADWIN_SPLIT_GROWTH) {
        double prefix = 0.0;
        for (int i = 0; i < k; i++) prefix += adwin_get_at(model, i);

        int n0 = k;
        int n1 = model->size - k;

        double mu0 = prefix / n0;
        double mu1 = (total_sum - prefix) / n1;

        double m = (double)(n0 * n1) / (n0 + n1);
        double eps = sqrt((1.0 / (2.0 * m)) * log(ADWIN_CONFIDENCE_NUM * model->total_n / model->delta));

        double ratio = fabs(mu0 - mu1) / (eps + 1e-6);
        if (ratio > model->last_score) model->last_score = ratio;
    }
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    adwin_model_t *model = (adwin_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    adwin_model_t *model = (adwin_model_t*)model_ptr;
    update_model(model, s);
    p.score = (float)model->last_score;
    // Auto-tuner will set y_pred in benchmark.c based on score
    p.y_pred = 0;
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(adwin_model_t)) {
            g_allocated_memory -= sizeof(adwin_model_t);
        } else {
            g_allocated_memory = 0;
        }
        free(model_ptr);
    }
}

const algo_interface_t adwin_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
