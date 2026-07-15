/******************************************************************************
 * File: cms.c
 *
 * Purpose:
 * Implements the Count-Min Sketch algorithm for anomaly detection.
 * Maps incoming categorical signatures into a 2D array of counters using 
 * multiple seeded hash functions. The anomaly score is computed as the 
 * observed frequency fraction of the signature over the sliding window.
 ******************************************************************************/
#include "cms.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern size_t g_allocated_memory;

/*=========================================================
                Hashing and Utilities
=========================================================*/

/*
 * fnv1a_seeded()
 *
 * Computes the FNV-1a 32-bit hash of a string with a custom XOR seed.
 * This provides the independent hash functions required by the CMS depth.
 *
 * Parameters:
 *   key  - Null-terminated string to hash.
 *   seed - Unique seed value for this hash tier.
 *
 * Return:
 *   32-bit hash value.
 */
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

/*
 * cms_reset()
 *
 * Zeros out the counter table and resets the global observation count.
 * Used to implement sliding window behavior to adapt to concept drift.
 *
 * Parameters:
 *   c - Pointer to the CMS model state.
 *
 * Return:
 *   None
 */
static void cms_reset(cms_model_t *c)
{
    memset(c->table, 0, (size_t)c->depth * (size_t)c->width * sizeof(uint64_t));
    c->total = 0;
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates the CMS model and its 2D counter table. Initializes the FNV 
 * hash seeds dynamically using prime offsets.
 *
 * Parameters:
 *   config - Hyperparameters (width, depth, threshold, window_size).
 *   schema - Unused by CMS.
 *
 * Return:
 *   Allocated cms_model_t pointer, or NULL on failure.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    cms_model_t *c = (cms_model_t *)track_calloc(1, sizeof(cms_model_t));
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

    c->table = (uint64_t *)track_calloc((size_t)c->depth * (size_t)c->width, sizeof(uint64_t));
    if (!c->table) {
        track_free(c, sizeof(cms_model_t));
        return NULL;
    }
    
    return c;
}

/*
 * cms_query()
 *
 * Queries the sketch for the estimated frequency of a key.
 * By CMS design, it returns the minimum count across all hash rows.
 *
 * Parameters:
 *   c   - Pointer to the CMS model state.
 *   key - Null-terminated string signature to query.
 *
 * Return:
 *   Estimated occurrence count.
 */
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

/*
 * cms_build_key()
 *
 * Constructs a categorical string signature by joining the first few
 * columns of the CSV row.
 *
 * Parameters:
 *   tok     - Array of string tokens parsed from the CSV.
 *   tc      - Token count.
 *   key     - Output buffer for the signature.
 *   key_len - Size of the output buffer.
 *
 * Return:
 *   None
 */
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

/*
 * update_model()
 *
 * Ingests a new sample, parses its signature, increments the corresponding
 * buckets in the sketch, and caches its frequency fraction as the anomaly score.
 * Triggers a window reset if the sample count exceeds window_size.
 *
 * Parameters:
 *   c - Pointer to the CMS model state.
 *   s - New sample to process.
 *
 * Return:
 *   None
 */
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

/*
 * train()
 *
 * Batch processes historical samples to populate the initial sketch.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CMS model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    cms_model_t *model = (cms_model_t*)model_ptr;
    for (size_t i = 0; i < count; i++) {
        update_model(model, &samples[i]);
    }
}

/*
 * predict()
 *
 * Updates the sketch with a new sample and returns its frequency fraction.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CMS model.
 *   s         - The new sample to process.
 *
 * Return:
 *   Prediction struct containing the frequency fraction score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    cms_model_t *model = (cms_model_t*)model_ptr;
    update_model(model, s);
    p.score = model->last_score;
    p.y_pred = (p.score > model->threshold_fraction) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Deallocates the CMS model and its internal tables, updating the global
 * memory tracking counter.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the CMS model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        cms_model_t *c = (cms_model_t*)model_ptr;
        size_t mem_size = sizeof(cms_model_t) + (size_t)c->depth * (size_t)c->width * sizeof(uint64_t);
        if (g_allocated_memory >= mem_size) {
            g_allocated_memory -= mem_size;
        } else {
            g_allocated_memory = 0;
        }
        if (c->table) track_free(c->table,(size_t)c->depth * (size_t)c->width * sizeof(uint64_t));
        track_free(c, sizeof(cms_model_t));
    }
}

const algo_interface_t cms_algo = {
    .name = "cms",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
