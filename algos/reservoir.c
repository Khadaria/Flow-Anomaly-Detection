#include "reservoir.h"
#include <stdlib.h>
#include <math.h>

extern size_t g_allocated_memory;

static uint32_t rand_below(uint32_t n) {
    if (n == 0) return 0;
    uint32_t limit = (RAND_MAX / n) * n;
    uint32_t r;
    do {
        r = (uint32_t)rand();
    } while (r >= limit);
    return r % n;
}

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    reservoir_model_t *model = (reservoir_model_t*)malloc(sizeof(reservoir_model_t));
    if (model) {
        g_allocated_memory += sizeof(reservoir_model_t);
        model->k = config ? config->reservoir.k : 100;
        if (model->k < 1) model->k = 1;
        if (model->k > RESERVOIR_MAX_SIZE) model->k = RESERVOIR_MAX_SIZE;
        
        for (int i = 0; i < MAX_FEATURES; i++) {
            model->res_len[i] = 0;
            model->count_seen[i] = 0;
            model->run_sum[i] = 0.0;
            model->run_sumsq[i] = 0.0;
        }
    }
    return model;
}

static void update_model(reservoir_model_t *model, const Sample *s) {
    for (int fidx = 0; fidx < MAX_FEATURES; fidx++) {
        double v = s->x[fidx];
        int rl = model->res_len[fidx];
        
        model->count_seen[fidx]++;
        if (rl < model->k) {
            model->reservoirs[fidx][rl] = v;
            model->res_len[fidx] = rl + 1;
            model->run_sum[fidx] += v;
            model->run_sumsq[fidx] += v * v;
        } else {
            uint32_t j = rand_below((uint32_t)model->count_seen[fidx]);
            if (j < (uint32_t)model->k) {
                double old = model->reservoirs[fidx][j];
                model->run_sum[fidx] += v - old;
                model->run_sumsq[fidx] += v * v - old * old;
                model->reservoirs[fidx][j] = v;
            }
        }
    }
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    reservoir_model_t *model = (reservoir_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    reservoir_model_t *model = (reservoir_model_t*)model_ptr;
    double max_z = 0.0;
    
    for (int fidx = 0; fidx < MAX_FEATURES; fidx++) {
        int rl = model->res_len[fidx];
        double v = s->x[fidx];
        
        if (rl >= 2) {
            double mu = model->run_sum[fidx] / rl;
            double var = model->run_sumsq[fidx] / rl - mu * mu;
            if (var > 1e-12) {
                double sd = sqrt(var);
                double z = fabs(v - mu) / sd;
                if (z > max_z) max_z = z;
            }
        }
    }
    
    p.score = (float)max_z;
    p.y_pred = 0;
    
    // Online update
    update_model(model, s);
    
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        if (g_allocated_memory >= sizeof(reservoir_model_t)) {
            g_allocated_memory -= sizeof(reservoir_model_t);
        } else {
            g_allocated_memory = 0;
        }
        free(model_ptr);
    }
}

const algo_interface_t reservoir_algo = {
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
