#include "euclidean.h"
#include "../benchmark/benchmark.h"
#include <math.h>
#include <stdlib.h>

typedef struct {
    float mu[MAX_FEATURES];
    size_t num_features;
    float threshold;
} euclidean_model_t;

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    // We allocate memory for the model.
    euclidean_model_t *model = (euclidean_model_t*)track_malloc(sizeof(euclidean_model_t));
    if (model) {
        // Assume maximum features since we don't have global config here anymore,
        // or we could use the dataset's num_features during train.
        // For Euclidean, it's safer to zero out everything.
        for (size_t i = 0; i < MAX_FEATURES; i++) {
            model->mu[i] = 0.0f;
        }
        model->num_features = 0;
        model->threshold = config ? config->euclid.threshold : 2.0f;
    }
    return model;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    euclidean_model_t *model = (euclidean_model_t*)model_ptr;
    
    // We can infer num_features from the dataset, but since we don't pass it, 
    // let's assume MAX_FEATURES or pass it through config. 
    // Wait, the interface doesn't pass num_features to train. 
    // Let's just use MAX_FEATURES for now, or we can check the non-zero features.
    // Actually, in config.h we defined MAX_FEATURES as 12. Let's just compute mean for all 12.
    // Any unused feature will be 0.0, so mean is 0.0, diff is 0.0. No harm.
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
    
    euclidean_model_t *model = (euclidean_model_t*)model_ptr;
    float sum_sq = 0.0f;
    
    for (size_t j = 0; j < model->num_features; j++) {
        float diff = s->x[j] - model->mu[j];
        sum_sq += diff * diff;
    }
    
    p.score = sqrtf(sum_sq);
    p.y_pred = (p.score > model->threshold) ? 1 : 0;
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        track_free(model_ptr, sizeof(euclidean_model_t));
    }
}

const algo_interface_t algo_euclidean = {
    .name = "Euclidean",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
