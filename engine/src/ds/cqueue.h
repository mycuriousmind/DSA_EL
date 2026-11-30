#ifndef OSIM_DS_CQUEUE_H
#define OSIM_DS_CQUEUE_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct {
    int *items;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t size;
    ds_metrics_t metrics;
} cqueue_t;

bool cqueue_init(cqueue_t *queue, size_t capacity);
void cqueue_destroy(cqueue_t *queue);
bool cqueue_enqueue(cqueue_t *queue, int value);
bool cqueue_dequeue(cqueue_t *queue, int *out_value);
bool cqueue_peek(const cqueue_t *queue, int *out_value);

#endif
