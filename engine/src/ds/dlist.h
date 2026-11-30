#ifndef OSIM_DS_DLIST_H
#define OSIM_DS_DLIST_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct dlist_node {
    int value;
    struct dlist_node *previous;
    struct dlist_node *next;
} dlist_node_t;

typedef struct {
    dlist_node_t *head;
    dlist_node_t *tail;
    size_t size;
    ds_metrics_t metrics;
} dlist_t;

void dlist_init(dlist_t *list);
void dlist_destroy(dlist_t *list);
dlist_node_t *dlist_push_front(dlist_t *list, int value);
dlist_node_t *dlist_find(dlist_t *list, int value);
bool dlist_move_front(dlist_t *list, dlist_node_t *node);
bool dlist_remove(dlist_t *list, dlist_node_t *node, int *out_value);
bool dlist_pop_back(dlist_t *list, int *out_value);

#endif
