#ifndef OSIM_DS_BINTREE_H
#define OSIM_DS_BINTREE_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct bintree_node {
    int value;
    struct bintree_node *parent;
    struct bintree_node *left;
    struct bintree_node *right;
} bintree_node_t;

typedef struct {
    bintree_node_t *root;
    size_t size;
    ds_metrics_t metrics;
} bintree_t;

bool bintree_init(bintree_t *tree, int root_value);
void bintree_destroy(bintree_t *tree);
bool bintree_split(bintree_t *tree, bintree_node_t *node,
                   int left_value, int right_value);
bool bintree_merge_leaves(bintree_t *tree, bintree_node_t *node);
size_t bintree_leaf_count(bintree_t *tree);

#endif
