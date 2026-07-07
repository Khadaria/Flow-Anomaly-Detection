/******************************************************************************
 * File: iforest.c
 *
 * Purpose:
 * Implements the Isolation Forest anomaly detection algorithm.
 * Constructs an ensemble of random trees using sub-samples of the training 
 * data. The anomaly score is computed based on the average path length 
 * required to isolate a sample across all trees.
 ******************************************************************************/
#include "iforest.h"
#include "../benchmark/benchmark.h"
#include <stdlib.h>
#include <math.h>

/*=========================================================
                Data Structures
=========================================================*/

/*
 * iforest_node_t
 *
 * Node structure for the Isolation Tree (iTree).
 *
 * Members:
 *   split_feature - Index of the feature used to split (-1 if leaf node).
 *   split_value   - Feature threshold value for the split.
 *   size          - Number of training samples that fall into this node.
 *   left          - Pointer to the left child node.
 *   right         - Pointer to the right child node.
 */
typedef struct iforest_node {
    int split_feature;
    float split_value;
    int size;
    struct iforest_node *left;
    struct iforest_node *right;
} iforest_node_t;

/*
 * iforest_model_t
 *
 * Internal state for the Isolation Forest model.
 *
 * Members:
 *   trees          - Array of pointers to the root nodes of the ensemble.
 *   num_trees      - Total number of trees in the forest.
 *   subsample_size - Number of samples used to train each individual tree.
 *   c_n            - Normalization factor for the average path length (c(n)).
 *   num_features   - Number of features in the input data.
 *   threshold      - Score threshold above which a sample is deemed anomalous.
 */
typedef struct {
    iforest_node_t **trees;
    size_t num_trees;
    size_t subsample_size;
    float c_n;
    size_t num_features;
    float threshold;
} iforest_model_t;

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * calc_c()
 *
 * Computes the average path length of unsuccessful searches in a Binary 
 * Search Tree (BST), which is used to normalize the isolation path length.
 *
 * Parameters:
 *   n - The number of samples in the tree or sub-tree.
 *
 * Return:
 *   Normalization factor c(n).
 */
static float calc_c(size_t n) {
    if (n <= 1) return 0.0f;
    if (n == 2) return 1.0f;
    return 2.0f * (logf((float)(n - 1)) + 0.5772156649f) - (2.0f * (float)(n - 1) / (float)n);
}

/*
 * randf()
 *
 * Generates a random float in the range [0.0, 1.0).
 *
 * Return:
 *   Random float.
 */
static float randf() {
    return (float)rand() / ((float)RAND_MAX + 1.0f);
}

/*=========================================================
                Tree Construction and Traversal
=========================================================*/

/*
 * build_iTree()
 *
 * Recursively builds a single Isolation Tree (iTree).
 * Selects a random feature and a random split value between the min and max
 * of that feature, partitioning the data into left and right branches until 
 * the max height is reached or the node cannot be split further.
 *
 * Parameters:
 *   X            - Array of sample pointers falling into the current node.
 *   n            - Number of samples in X.
 *   curr_height  - Current depth in the tree.
 *   max_height   - Maximum allowed depth for the tree.
 *   num_features - Total number of available features.
 *
 * Return:
 *   Pointer to the root node of the constructed sub-tree.
 */
static iforest_node_t* build_iTree(Sample **X, size_t n, size_t curr_height, size_t max_height, size_t num_features) {
    iforest_node_t *node = (iforest_node_t*)track_malloc(sizeof(iforest_node_t));
    if (!node) return NULL;
    
    node->left = NULL;
    node->right = NULL;
    node->size = (int)n;
    
    if (curr_height >= max_height || n <= 1) {
        node->split_feature = -1; 
        return node;
    }
    
    int q = rand() % num_features;
    
    float min_val = X[0]->x[q];
    float max_val = X[0]->x[q];
    for (size_t i = 1; i < n; i++) {
        if (X[i]->x[q] < min_val) min_val = X[i]->x[q];
        if (X[i]->x[q] > max_val) max_val = X[i]->x[q];
    }
    
    if (min_val == max_val) {
        node->split_feature = -1;
        return node;
    }
    
    float p = min_val + randf() * (max_val - min_val);
    
    node->split_feature = q;
    node->split_value = p;
    
    Sample **X_l = (Sample**)track_malloc(n * sizeof(Sample*));
    Sample **X_r = (Sample**)track_malloc(n * sizeof(Sample*));
    size_t l_idx = 0;
    size_t r_idx = 0;
    
    for (size_t i = 0; i < n; i++) {
        if (X[i]->x[q] < p) {
            X_l[l_idx++] = X[i];
        } else {
            X_r[r_idx++] = X[i];
        }
    }
    
    node->left = build_iTree(X_l, l_idx, curr_height + 1, max_height, num_features);
    node->right = build_iTree(X_r, r_idx, curr_height + 1, max_height, num_features);
    
    track_free(X_l, n * sizeof(Sample*));
    track_free(X_r, n * sizeof(Sample*));
    
    return node;
}

/*
 * path_length()
 *
 * Recursively computes the path length to isolate a given sample in the iTree.
 * If the sample reaches a leaf node before isolation, the path length is 
 * augmented by an estimation factor c(size).
 *
 * Parameters:
 *   s           - The sample to evaluate.
 *   node        - Current tree node.
 *   curr_height - Current depth in the traversal.
 *
 * Return:
 *   Calculated path length.
 */
static float path_length(const Sample *s, iforest_node_t *node, size_t curr_height) {
    if (!node) return (float)curr_height;
    if (node->split_feature == -1) {
        return (float)curr_height + calc_c(node->size);
    }
    
    int q = node->split_feature;
    if (s->x[q] < node->split_value) {
        return path_length(s, node->left, curr_height + 1);
    } else {
        return path_length(s, node->right, curr_height + 1);
    }
}

/*
 * free_iTree()
 *
 * Recursively deallocates the memory used by an iTree.
 *
 * Parameters:
 *   node - Root node of the tree or sub-tree.
 *
 * Return:
 *   None
 */
static void free_iTree(iforest_node_t *node) {
    if (!node) return;
    free_iTree(node->left);
    free_iTree(node->right);
    track_free(node, sizeof(iforest_node_t));
}

/*=========================================================
                Algorithm Lifecycle
=========================================================*/

/*
 * init()
 *
 * Allocates and initializes the Isolation Forest model state, configuring
 * the number of trees, subsample size, and the anomaly threshold.
 *
 * Parameters:
 *   config - Global configuration object.
 *   schema - Unused.
 *
 * Return:
 *   Opaque pointer to the allocated iforest_model_t.
 */
static void* init(const AlgorithmConfig *config, schema_t schema) {
    (void)schema;
    iforest_model_t *model = (iforest_model_t*)track_malloc(sizeof(iforest_model_t));
    if (model) {
        if (config) {
            model->num_trees = config->iforest.num_trees > 0 ? config->iforest.num_trees : 100;
            model->subsample_size = config->iforest.subsample_size > 0 ? config->iforest.subsample_size : 256;
        } else {
            model->num_trees = 100;
            model->subsample_size = 256;
        }
        if (config) {
            model->threshold = config->iforest.threshold;
        } else {
            model->threshold = 0.6f;
        }
        model->num_features = MAX_FEATURES;
        model->trees = NULL;
    }
    return model;
}

/*
 * train()
 *
 * Trains the Isolation Forest model by building an ensemble of iTrees.
 * For each tree, it draws a random subsample (without replacement fallback to with replacement style) 
 * from the historical dataset.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the iforest model.
 *   samples   - Array of historical samples.
 *   count     - Number of samples available for training.
 *
 * Return:
 *   None
 */
static void train(void *model_ptr, const Sample *samples, size_t count) {
    if (!model_ptr || !samples || count == 0) return;
    
    iforest_model_t *model = (iforest_model_t*)model_ptr;
    
    if (model->subsample_size > count) model->subsample_size = count;
    model->c_n = calc_c(model->subsample_size);
    
    model->trees = (iforest_node_t**)track_malloc(model->num_trees * sizeof(iforest_node_t*));
    size_t max_height = (size_t)ceilf(log2f((float)model->subsample_size));
    
    Sample **sample_ptrs = (Sample**)track_malloc(model->subsample_size * sizeof(Sample*));
    
    for (size_t t = 0; t < model->num_trees; t++) {
        for (size_t i = 0; i < model->subsample_size; i++) {
            sample_ptrs[i] = (Sample*)&samples[i];
        }
        for (size_t i = model->subsample_size; i < count; i++) {
            size_t j = rand() % (i + 1);
            if (j < model->subsample_size) {
                sample_ptrs[j] = (Sample*)&samples[i];
            }
        }
        
        model->trees[t] = build_iTree(sample_ptrs, model->subsample_size, 0, max_height, model->num_features);
    }
    
    track_free(sample_ptrs, model->subsample_size * sizeof(Sample*));
}

/*
 * predict()
 *
 * Evaluates an incoming sample against the trained iForest.
 * Averages the path length across all trees to compute the final anomaly score
 * in the range [0.0, 1.0]. A score > threshold indicates an anomaly.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the iforest model.
 *   s         - The new sample to score.
 *
 * Return:
 *   Prediction struct containing the normalized anomaly score.
 */
static Prediction predict(void *model_ptr, const Sample *s) {
    Prediction p = {0, 0.0f};
    if (!model_ptr || !s) return p;
    
    iforest_model_t *m = (iforest_model_t*)model_ptr;
    if (m->num_trees == 0) return p;
    
    float avg_path = 0.0f;
    for (size_t t = 0; t < m->num_trees; t++) {
        avg_path += path_length(s, m->trees[t], 0);
    }
    avg_path /= (float)m->num_trees;
    
    p.score = powf(2.0f, -avg_path / m->c_n);
    p.y_pred = (p.score > m->threshold) ? 1 : 0;
    return p;
}

/*
 * cleanup()
 *
 * Frees the entire Isolation Forest model, including all iTrees.
 *
 * Parameters:
 *   model_ptr - Opaque pointer to the iforest model.
 *
 * Return:
 *   None
 */
static void cleanup(void *model_ptr) {
    if (model_ptr) {
        iforest_model_t *m = (iforest_model_t*)model_ptr;
        if (m->trees) {
            for (size_t t = 0; t < m->num_trees; t++) {
                free_iTree(m->trees[t]);
            }
            track_free(m->trees, m->num_trees * sizeof(iforest_node_t*));
        }
        track_free(m, sizeof(iforest_model_t));
    }
}

const algo_interface_t algo_iforest = {
    .name = "Isolation Forest",
    .init = init,
    .train = train,
    .predict = predict,
    .cleanup = cleanup
};
