#include "cqueue.h"

#include <stdint.h>
#include <stdlib.h>

bool cqueue_init(cqueue_t *queue, size_t capacity) {
    if (queue == NULL || capacity == 0U || capacity > SIZE_MAX / sizeof(int)) {
        return false;
    }
    queue->items = (int *)malloc(capacity * sizeof(*queue->items));
    if (queue->items == NULL) {
        return false;
    }
    queue->capacity = capacity;
    queue->head = 0U;
    queue->tail = 0U;
    queue->size = 0U;
    ds_metrics_reset(&queue->metrics);
    return true;
}

void cqueue_destroy(cqueue_t *queue) {
    if (queue == NULL) {
        return;
    }
    free(queue->items);
    queue->items = NULL;
    queue->capacity = 0U;
    queue->head = 0U;
    queue->tail = 0U;
    queue->size = 0U;
    ds_metrics_reset(&queue->metrics);
}

bool cqueue_enqueue(cqueue_t *queue, int value) {
    if (queue == NULL || queue->items == NULL || queue->size == queue->capacity) {
        return false;
    }
    queue->items[queue->tail] = value;
    queue->tail = (queue->tail + 1U) % queue->capacity;
    queue->size++;
    queue->metrics.pointer_moves++;
    return true;
}

bool cqueue_dequeue(cqueue_t *queue, int *out_value) {
    if (queue == NULL || queue->items == NULL || queue->size == 0U) {
        return false;
    }
    if (out_value != NULL) {
        *out_value = queue->items[queue->head];
    }
    queue->head = (queue->head + 1U) % queue->capacity;
    queue->size--;
    queue->metrics.pointer_moves++;
    return true;
}

bool cqueue_peek(const cqueue_t *queue, int *out_value) {
    if (queue == NULL || queue->items == NULL || queue->size == 0U) {
        return false;
    }
    if (out_value != NULL) {
        *out_value = queue->items[queue->head];
    }
    return true;
}
