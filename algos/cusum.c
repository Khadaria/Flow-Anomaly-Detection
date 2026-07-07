#include "cusum.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    cusum_model_t *model = (cusum_model_t*)malloc(sizeof(cusum_model_t));
    if (model) {
        g_allocated_memory += sizeof(cusum_model_t);
        model->threshold = config ? config->cusum.threshold : 5.0;
        model->drift = config ? config->cusum.drift : 0.05;
        model->pos_sum = 0.0;
        model->neg_sum = 0.0;
        model->mu = 0.0;
        model->M2 = 0.0;
        model->n = 0;
    }
    return model;
}

static void update_model(cusum_model_t *model, const Sample *s) {
    double sum = 0.0;
    for (int i = 0; i < MAX_FEATURES; i++) {
        sum += s->x[i];
    }
    double mean_feat = sum / MAX_FEATURES;

    model->n++;
    double delta = mean_feat - model->mu;
    model->mu += delta / model->n;
    model->M2 += delta * (mean_feat - model->mu);

    if (model->n < CUSUM_WARMUP_SAMPLES) return;

    double sigma = sqrt(model->M2 / model->n);
    double z = (mean_feat - model->mu) / (sigma + 1e-6);

    model->mu = (1.0 - CUSUM_EMA_ALPHA) * model->mu + CUSUM_EMA_ALPHA * mean_feat;

    model->pos_sum += z - model->drift;
    if (model->pos_sum < 0.0) model->pos_sum = 0.0;

    model->neg_sum += -z - model->drift;
    if (model->neg_sum < 0.0) model->neg_sum = 0.0;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    cusum_model_t *model = (cusum_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    cusum_model_t *model = (cusum_model_t*)model_ptr;
    update_model(model, s);
    p.score = (float)(model->pos_sum > model->neg_sum ? model->pos_sum : model->neg_sum);
    // Auto-tuner will handle y_pred
    p.y_pred = 0;
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(cusum_model_t)) {
            g_allocated_memory -= sizeof(cusum_model_t);
        } else {
            g_allocated_memory = 0;
        }
        free(model_ptr);
    }
}

const algo_interface_t cusum_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
