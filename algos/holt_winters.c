#include "holt_winters.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdlib.h>

typedef struct {
    float L;
    float T;
    float alpha;
    float beta;
    size_t signal_idx;
    float threshold;
} hw_model_t;

static size_t get_signal_index(hw_signal_t signal) {
    if (signal == HW_SIGNAL_BYTE_RATE) return 3; 
    if (signal == HW_SIGNAL_PKT_RATE) return 4;  
    return 3;
}

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    hw_model_t *model = (hw_model_t*)track_malloc(sizeof(hw_model_t));
    if (model) {
        if (config) {
            model->alpha = config->holt_winters.alpha;
            model->beta = config->holt_winters.beta;
            model->signal_idx = get_signal_index(config->holt_winters.current_hw_signal);
        } else {
            model->alpha = 0.2f;
            model->beta = 0.1f;
            model->signal_idx = get_signal_index(HW_SIGNAL_NONE);
            model->threshold = 0.5f;
        }
        if (config) {
            model->threshold = config->holt_winters.threshold;
        }
        model->L = 0.0f;
        model->T = 0.0f;
    }
    return model;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    hw_model_t *model = (hw_model_t*)model_ptr;
    
    float first_val = samples[0].x[model->signal_idx];
    model->L = first_val;
    model->T = 0.0f;
    
    if (count > 1) {
        model->T = samples[1].x[model->signal_idx] - first_val;
    }
    
    for (size_t i = 1; i < count; i++) {
        float y = samples[i].x[model->signal_idx];
        float next_L = model->alpha * y + (1.0f - model->alpha) * (model->L + model->T);
        float next_T = model->beta * (next_L - model->L) + (1.0f - model->beta) * model->T;
        model->L = next_L;
        model->T = next_T;
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    hw_model_t *m = (hw_model_t*)model_ptr;
    float y = s->x[m->signal_idx];
    float forecast = m->L + m->T;
    float score = fabsf(y - forecast);
    
    float next_L = m->alpha * y + (1.0f - m->alpha) * (m->L + m->T);
    float next_T = m->beta * (next_L - m->L) + (1.0f - m->beta) * m->T;
    
    m->L = next_L;
    m->T = next_T;
    
    p.score = score;
    p.y_pred = (p.score > m->threshold) ? 1 : 0;
    
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(hw_model_t));
    }
}

const algo_interface_t algo_holt_winters = {
    .name = "Holt-Winters",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
