#ifndef OSIM_DS_HEAP_H
#define OSIM_DS_HEAP_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct {
    int value;
    int key;
    int tie;
} heap_item_t;

typedef struct {
    heap_item_t *items;
    size_t size;
    size_t capacity;
    ds_metrics_t metrics;
} heap_t;

bool heap_init(heap_t *heap, size_t initial_capacity);
void heap_destroy(heap_t *heap);
bool heap_push(heap_t *heap, heap_item_t item);
bool heap_pop(heap_t *heap, heap_item_t *out_item);
bool heap_peek(const heap_t *heap, heap_item_t *out_item);
bool heap_is_valid(const heap_t *heap);

#endif
