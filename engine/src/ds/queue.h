#ifndef OSIM_DS_QUEUE_H
#define OSIM_DS_QUEUE_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct queue_node queue_node_t;

typedef struct {
    queue_node_t *front;
    queue_node_t *back;
    size_t size;
    ds_metrics_t metrics;
} queue_t;

void queue_init(queue_t *queue);
void queue_destroy(queue_t *queue);
bool queue_enqueue(queue_t *queue, int value);
bool queue_dequeue(queue_t *queue, int *out_value);
bool queue_peek(const queue_t *queue, int *out_value);
bool queue_remove_first(queue_t *queue, int value);
void queue_visit(const queue_t *queue, void (*visitor)(int, void *), void *context);

#endif
