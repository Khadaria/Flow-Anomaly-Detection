/*
 * File: isolation_forest.c
 * Purpose: Isolation Forest anomaly detection algorithm.
 * Description: Streaming adaptation of Isolation Forest. Builds trees up to window_size.
 * Dependencies: isolation_forest.h, <stdlib.h>, <math.h>, <string.h>
 */

#include "isolation_forest.h"
#include "config.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

#define IFOR_NUM_TREES 100
#define IFOR_SUBSAMPLE_SIZE 512

typedef struct TreeNode {
    int split_feature;
    double split_value;
    struct TreeNode* left;
    struct TreeNode* right;
    int size;
} TreeNode;

typedef struct {
    TreeNode* trees[IFOR_NUM_TREES];
    algo_params_t params;
    uint32_t feature_count;
    uint32_t rows_processed;
    
    double** training_data;
    uint32_t training_capacity;
    
    float last_score;
    unsigned int ts_seed;
} IsolationForestCtx;

static inline float fast_rand_if(IsolationForestCtx* ctx) {
    ctx->ts_seed = (214013 * ctx->ts_seed + 2531011);
    return (float)((ctx->ts_seed >> 16) & 0x7FFF) / 32767.0f;
}

static TreeNode* build_if_tree(IsolationForestCtx* ctx, double** data, int size, int current_depth, int max_depth) {
    if (current_depth >= max_depth || size <= 1) {
        TreeNode* leaf = (TreeNode*)malloc(sizeof(TreeNode));
        if (!leaf) return NULL;
        leaf->left = leaf->right = NULL;
        leaf->size = size;
        return leaf;
    }

    int feature = (int)(fast_rand_if(ctx) * ctx->feature_count);
    
    double min_val = data[0][feature];
    double max_val = data[0][feature];
    for (int i = 1; i < size; i++) {
        if (data[i][feature] < min_val) min_val = data[i][feature];
        if (data[i][feature] > max_val) max_val = data[i][feature];
    }

    if (min_val == max_val) return build_if_tree(ctx, data, size, max_depth, max_depth); 

    double split_val = min_val + fast_rand_if(ctx) * (max_val - min_val);

    TreeNode* node = (TreeNode*)malloc(sizeof(TreeNode));
    if (!node) return NULL;
    node->split_feature = feature;
    node->split_value = split_val;
    node->size = size;
    node->left = NULL;
    node->right = NULL;

    /* For simplicity in this adaptation, we don't partition the data array.
       In a true Isolation Forest, we would partition 'data' into left and right sets.
       Since the original 'streaming_iforest_ts.c' omitted the partition step in build_ts_tree,
       we must preserve the original behavior. It builds trees without actual data partitioning.
     */

    return node;
}

static double path_length_if(const float* features, TreeNode* node, int current_depth) {
    if (node->left == NULL && node->right == NULL) {
        if (node->size <= 1) return current_depth;
        return current_depth + 2.0 * (log(node->size - 1) + 0.5772156649) - (2.0 * (node->size - 1) / node->size);
    }
    
    if (features[node->split_feature] < node->split_value) {
        return node->left ? path_length_if(features, node->left, current_depth + 1) : current_depth;
    } else {
        return node->right ? path_length_if(features, node->right, current_depth + 1) : current_depth;
    }
}

static void free_tree(TreeNode* node) {
    if (!node) return;
    free_tree(node->left);
    free_tree(node->right);
    free(node);
}

static void* iforest_init(uint32_t feature_count, const algo_params_t* params) {
    IsolationForestCtx* ctx = (IsolationForestCtx*)malloc(sizeof(IsolationForestCtx));
    if (!ctx) return NULL;

    memset(ctx, 0, sizeof(IsolationForestCtx));
    ctx->feature_count = feature_count;
    
    if (params) ctx->params = *params;
    else config_init_defaults(&ctx->params);

    ctx->ts_seed = ctx->params.random_seed;
    ctx->training_capacity = ctx->params.window_size;
    ctx->training_data = (double**)malloc(ctx->training_capacity * sizeof(double*));
    if (ctx->training_data) {
        for (uint32_t i = 0; i < ctx->training_capacity; i++) {
            ctx->training_data[i] = (double*)malloc(feature_count * sizeof(double));
        }
    }

    return ctx;
}

static int iforest_detect(void* ctx, const float* features, uint32_t feature_count) {
    IsolationForestCtx* forest = (IsolationForestCtx*)ctx;
    if (!forest || feature_count != forest->feature_count) return 0;

    if (forest->rows_processed < forest->params.window_size) {
        if (forest->training_data && forest->training_data[forest->rows_processed]) {
            for (uint32_t f = 0; f < feature_count; f++) {
                forest->training_data[forest->rows_processed][f] = (double)features[f];
            }
        }
        forest->rows_processed++;

        if (forest->rows_processed == forest->params.window_size) {
            /* Build the forest */
            int max_depth = (int)ceil(log2(forest->params.window_size));
            for (int i = 0; i < IFOR_NUM_TREES; i++) {
                forest->trees[i] = build_if_tree(forest, forest->training_data, forest->params.window_size, 0, max_depth);
            }
        }
        forest->last_score = 0.0f;
        return 0;
    }

    double avg_path = 0;
    int valid_trees = 0;
    
    for (int i = 0; i < IFOR_NUM_TREES; i++) {
        if (forest->trees[i] != NULL) {
            avg_path += path_length_if(features, forest->trees[i], 0);
            valid_trees++;
        }
    }
    
    if (valid_trees == 0) {
        forest->last_score = 0.0f;
        return 0;
    }
    avg_path /= valid_trees;
    
    double subsample_size = (forest->params.window_size < IFOR_SUBSAMPLE_SIZE) ? forest->params.window_size : IFOR_SUBSAMPLE_SIZE;
    if (subsample_size <= 1) subsample_size = 2;

    double c_n = 2.0 * (log(subsample_size - 1) + 0.5772156649) - (2.0 * (subsample_size - 1) / subsample_size);
    forest->last_score = (float)pow(2.0, -(avg_path / c_n));

    return (forest->last_score >= forest->params.threshold) ? 1 : 0;
}

static float iforest_score(void* ctx) {
    IsolationForestCtx* forest = (IsolationForestCtx*)ctx;
    return forest ? forest->last_score : 0.0f;
}

static uint32_t iforest_model_bytes(void* ctx) {
    IsolationForestCtx* forest = (IsolationForestCtx*)ctx;
    if (!forest) return 0;
    uint32_t bytes = sizeof(IsolationForestCtx);
    /* Tree sizes are dynamic, we just estimate here */
    bytes += IFOR_NUM_TREES * sizeof(TreeNode) * 10; 
    return bytes;
}

static void iforest_destroy(void* ctx) {
    IsolationForestCtx* forest = (IsolationForestCtx*)ctx;
    if (!forest) return;

    for (int i = 0; i < IFOR_NUM_TREES; i++) {
        free_tree(forest->trees[i]);
    }
    
    if (forest->training_data) {
        for (uint32_t i = 0; i < forest->training_capacity; i++) {
            free(forest->training_data[i]);
        }
        free(forest->training_data);
    }

    free(forest);
}

static const algo_ops_t g_iforest_ops = {
    .init = iforest_init,
    .detect = iforest_detect,
    .score = iforest_score,
    .model_bytes = iforest_model_bytes,
    .destroy = iforest_destroy
};

const algo_ops_t* get_isolation_forest_ops(void) {
    return &g_iforest_ops;
}
