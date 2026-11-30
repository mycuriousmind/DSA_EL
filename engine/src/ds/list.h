#ifndef OSIM_DS_LIST_H
#define OSIM_DS_LIST_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct list_node {
    int value;
    struct list_node *next;
} list_node_t;

typedef struct {
    list_node_t *head;
    list_node_t *tail;
    size_t size;
    ds_metrics_t metrics;
} list_t;

void list_init(list_t *list);
void list_destroy(list_t *list);
bool list_push_front(list_t *list, int value);
bool list_push_back(list_t *list, int value);
bool list_remove_first(list_t *list, int value);
bool list_find(list_t *list, int value, int *out_value);

#endif
