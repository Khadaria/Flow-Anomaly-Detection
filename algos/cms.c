#include "cms.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern size_t g_allocated_memory;

static uint32_t fnv1a_seeded(const char *key, uint32_t seed)
{
    uint32_t hash = CMS_FNV_OFFSET_32 ^ seed;
    const unsigned char *p = (const unsigned char *)key;
    while (*p) {
        hash ^= (uint32_t)(*p++);
        hash *= CMS_FNV_PRIME_32;
    }
    return hash;
}

static void cms_reset(cms_model_t *c)
{
    memset(c->table, 0, (size_t)c->depth * (size_t)c->width * sizeof(uint64_t));
    c->total = 0;
}

static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    cms_model_t *c = (cms_model_t *)calloc(1, sizeof(cms_model_t));
    if (!c) return NULL;

    c->width = config ? config->cms.width : 0;
    c->depth = config ? config->cms.depth : 0;
    c->threshold_fraction = config ? config->cms.threshold : 0;
    c->window_size = config ? config->cms.window_size : 0;

    if (c->width <= 0) c->width = CMS_DEFAULT_WIDTH;
    if (c->depth <= 0) c->depth = CMS_DEFAULT_DEPTH;
    if (c->depth > CMS_MAX_DEPTH) c->depth = CMS_MAX_DEPTH;
    if (c->window_size <= 0) c->window_size = CMS_DEFAULT_WINDOW;
    if (c->threshold_fraction <= 0.0) c->threshold_fraction = CMS_DEFAULT_THRESHOLD;

    for (int i = 0; i < c->depth; i++)
        c->seeds[i] = (uint32_t)(104729u + (uint32_t)i * 7919u);

    c->table = (uint64_t *)calloc((size_t)c->depth * (size_t)c->width, sizeof(uint64_t));
    if (!c->table) {
        free(c);
        return NULL;
    }
    
    g_allocated_memory += sizeof(cms_model_t) + (size_t)c->depth * (size_t)c->width * sizeof(uint64_t);

    return c;
}

static uint64_t cms_query(const cms_model_t *c, const char *key)
{
    uint64_t min_count = UINT64_MAX;
    for (int i = 0; i < c->depth; i++) {
        uint32_t col = fnv1a_seeded(key, c->seeds[i]) % (uint32_t)c->width;
        uint64_t cnt = c->table[(size_t)i * (size_t)c->width + col];
        if (cnt < min_count)
            min_count = cnt;
    }
    return (min_count == UINT64_MAX) ? 0 : min_count;
}

#define MAX_COL_LEN 256

static void cms_build_key(const char tok[][MAX_COL_LEN], int tc, char *key, size_t key_len)
{
    key[0] = '\0';
    if (tc > 3) {
        snprintf(key, key_len, "%s|%s|%s|%s", tok[0], tok[1], tok[2], tok[3]);
    } else if (tc > 0) {
        snprintf(key, key_len, "%s", tok[0]);
    } else {
        snprintf(key, key_len, "unknown");
    }
}

static void update_model(cms_model_t *c, const Sample *s) {
    if (c->total >= (uint64_t)c->window_size)
        cms_reset(c);

    char line_copy[1024];
    strncpy(line_copy, s->raw_csv_line, sizeof(line_copy));
    line_copy[sizeof(line_copy)-1] = '\0';
    
    char tok[10][MAX_COL_LEN];
    int tc = 0;
    
    char *token = strtok(line_copy, ",");
    while(token && tc < 10) {
        strncpy(tok[tc], token, MAX_COL_LEN);
        tok[tc][MAX_COL_LEN-1] = '\0';
        tc++;
        token = strtok(NULL, ",");
    }
    
    char key[CMS_MAX_KEY_LEN];
    cms_build_key(tok, tc, key, sizeof(key));

    for (int i = 0; i < c->depth; i++) {
        uint32_t col = fnv1a_seeded(key, c->seeds[i]) % (uint32_t)c->width;
        c->table[(size_t)i * (size_t)c->width + col]++;
    }
    c->total++;

    uint64_t freq = cms_query(c, key);
    double frac = (c->total > 0) ? ((double)freq / (double)c->total) : 0.0;
    c->last_score = (float)frac;
}

static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    cms_model_t *model = (cms_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    cms_model_t *model = (cms_model_t*)model_ptr;
    update_model(model, s);
    p.score = model->last_score;
    // Auto-tuner handles y_pred
    return p;
}

static void cleanup(void *model_ptr) {
    if (model_ptr) {
        cms_model_t *c = (cms_model_t*)model_ptr;
        size_t mem_size = sizeof(cms_model_t) + (size_t)c->depth * (size_t)c->width * sizeof(uint64_t);
        if (g_allocated_memory >= mem_size) {
            g_allocated_memory -= mem_size;
        } else {
            g_allocated_memory = 0;
        }
        if (c->table) free(c->table);
        free(c);
    }
}

const algo_interface_t cms_algo = {
    .name = "cms",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
