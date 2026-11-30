#include "bintree.h"

#include <stdlib.h>

static bintree_node_t *node_create(int value, bintree_node_t *parent) {
    bintree_node_t *node = (bintree_node_t *)malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }
    node->value = value;
    node->parent = parent;
    node->left = NULL;
    node->right = NULL;
    return node;
}

static void node_destroy(bintree_node_t *node) {
    if (node == NULL) {
        return;
    }
    node_destroy(node->left);
    node_destroy(node->right);
    free(node);
}

static size_t leaf_count(bintree_t *tree, const bintree_node_t *node) {
    if (node == NULL) {
        return 0U;
    }
    tree->metrics.node_visits++;
    if (node->left == NULL && node->right == NULL) {
        return 1U;
    }
    return leaf_count(tree, node->left) + leaf_count(tree, node->right);
}

bool bintree_init(bintree_t *tree, int root_value) {
    if (tree == NULL) {
        return false;
    }
    tree->root = node_create(root_value, NULL);
    if (tree->root == NULL) {
        tree->size = 0U;
        ds_metrics_reset(&tree->metrics);
        return false;
    }
    tree->size = 1U;
    ds_metrics_reset(&tree->metrics);
    return true;
}

void bintree_destroy(bintree_t *tree) {
    if (tree == NULL) {
        return;
    }
    node_destroy(tree->root);
    tree->root = NULL;
    tree->size = 0U;
    ds_metrics_reset(&tree->metrics);
}

bool bintree_split(bintree_t *tree, bintree_node_t *node,
                   int left_value, int right_value) {
    bintree_node_t *left;
    bintree_node_t *right;
    if (tree == NULL || node == NULL || node->left != NULL || node->right != NULL) {
        return false;
    }
    left = node_create(left_value, node);
    if (left == NULL) {
        return false;
    }
    right = node_create(right_value, node);
    if (right == NULL) {
        free(left);
        return false;
    }
    node->left = left;
    node->right = right;
    tree->size += 2U;
    tree->metrics.pointer_moves += 4U;
    return true;
}

bool bintree_merge_leaves(bintree_t *tree, bintree_node_t *node) {
    if (tree == NULL || node == NULL || node->left == NULL || node->right == NULL ||
        node->left->left != NULL || node->left->right != NULL ||
        node->right->left != NULL || node->right->right != NULL) {
        return false;
    }
    free(node->left);
    free(node->right);
    node->left = NULL;
    node->right = NULL;
    tree->size -= 2U;
    tree->metrics.pointer_moves += 2U;
    return true;
}

size_t bintree_leaf_count(bintree_t *tree) {
    if (tree == NULL) {
        return 0U;
    }
    return leaf_count(tree, tree->root);
}
