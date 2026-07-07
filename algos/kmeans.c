#include "kmeans.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

static double sq_dist(const float *a, const double *b) {
    double s = 0.0;
    for (int i = 0; i < MAX_FEATURES; ++i) { 
        double x = (double)a[i] - b[i]; 
        s += x * x; 
    }
    return s;
}

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    kmeans_model_t *model = (kmeans_model_t*)malloc(sizeof(kmeans_model_t));
    if (model) {
        g_allocated_memory += sizeof(kmeans_model_t);
        model->k = config ? config->kmeans.k : 2;
        if (model->k < 1) model->k = 1;
        if (model->k > KMEANS_MAX_CLUSTERS) model->k = KMEANS_MAX_CLUSTERS;
        
        model->warmup = config ? config->kmeans.warmup : 200;
        
        for (int i = 0; i < KMEANS_MAX_CLUSTERS; i++) {
            for (int j = 0; j < MAX_FEATURES; j++) {
                model->centroid[i][j] = 0.0;
            }
            model->count[i] = 0;
        }
        model->rows_seen = 0;
    }
    return model;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    kmeans_model_t *model = (kmeans_model_t*)model_ptr;
    
    for (size_t i = 0; i < count; i++) {
        const Sample *s = &samples[i];
        
        if (model->rows_seen < model->warmup) {
            int k = (int)(model->rows_seen % model->k);
            for (int f = 0; f < MAX_FEATURES; f++) {
                model->centroid[k][f] = (model->centroid[k][f] * model->count[k] + s->x[f]) / (model->count[k] + 1);
            }
            model->count[k]++;
        } else {
            int best = 0;
            double bestD = sq_dist(s->x, model->centroid[0]);
            for (int k = 1; k < model->k; ++k) {
                double d = sq_dist(s->x, model->centroid[k]);
                if (d < bestD) { bestD = d; best = k; }
            }
            
            model->count[best]++;
            double lr = 1.0 / (double)model->count[best];
            for (int f = 0; f < MAX_FEATURES; ++f) {
                model->centroid[best][f] += lr * (s->x[f] - model->centroid[best][f]);
            }
        }
        model->rows_seen++;
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    kmeans_model_t *model = (kmeans_model_t*)model_ptr;
    
    int best = 0;
    double bestD = sq_dist(s->x, model->centroid[0]);
    for (int k = 1; k < model->k; ++k) {
        double d = sq_dist(s->x, model->centroid[k]);
        if (d < bestD) { bestD = d; best = k; }
    }
    
    p.score = (float)sqrt(bestD);
    p.y_pred = 0;
    
    // Mini-batch update during testing as well
    model->count[best]++;
    double lr = 1.0 / (double)model->count[best];
    for (int f = 0; f < MAX_FEATURES; ++f) {
        model->centroid[best][f] += lr * (s->x[f] - model->centroid[best][f]);
    }
    
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(kmeans_model_t)) {
            g_allocated_memory -= sizeof(kmeans_model_t);
        } else {
            g_allocated_memory = 0;
        }
        free(model_ptr);
    }
}

const algo_interface_t kmeans_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
