#include "manhattan.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdlib.h>

typedef struct {
    float mu[MAX_FEATURES];
    size_t num_features;
    float threshold;
} manhattan_model_t;

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    manhattan_model_t *model = (manhattan_model_t*)track_malloc(sizeof(manhattan_model_t));
    if (model) {
        for (size_t i = 0; i < MAX_FEATURES; i++) {
            model->mu[i] = 0.0f;
        }
        model->num_features = 0;
        model->threshold = config ? config->manhattan.threshold : 5.0f;
    }
    return model;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    manhattan_model_t *model = (manhattan_model_t*)model_ptr;
    model->num_features = MAX_FEATURES;
    
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < model->num_features; j++) {
            model->mu[j] += samples[i].x[j];
        }
    }
    
    for (size_t j = 0; j < model->num_features; j++) {
        model->mu[j] /= (float)count;
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    manhattan_model_t *model = (manhattan_model_t*)model_ptr;
    float sum_abs = 0.0f;
    
    for (size_t j = 0; j < model->num_features; j++) {
        float diff = s->x[j] - model->mu[j];
        sum_abs += fabsf(diff);
    }
    
    p.score = sum_abs;
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(manhattan_model_t));
    }
}

const algo_interface_t algo_manhattan = {
    .name = "Manhattan",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
