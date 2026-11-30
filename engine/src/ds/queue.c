#include "queue.h"

#include <stdlib.h>

struct queue_node {
    int value;
    struct queue_node *next;
};

void queue_init(queue_t *queue) {
    if (queue == NULL) {
        return;
    }
    queue->front = NULL;
    queue->back = NULL;
    queue->size = 0U;
    ds_metrics_reset(&queue->metrics);
}

void queue_destroy(queue_t *queue) {
    int ignored;
    if (queue == NULL) {
        return;
    }
    while (queue_dequeue(queue, &ignored)) {
    }
    ds_metrics_reset(&queue->metrics);
}

bool queue_enqueue(queue_t *queue, int value) {
    queue_node_t *node;
    if (queue == NULL) {
        return false;
    }
    node = (queue_node_t *)malloc(sizeof(*node));
    if (node == NULL) {
        return false;
    }
    node->value = value;
    node->next = NULL;
    if (queue->back == NULL) {
        queue->front = node;
        queue->back = node;
        queue->metrics.pointer_moves += 2U;
    } else {
        queue->back->next = node;
        queue->back = node;
        queue->metrics.pointer_moves += 2U;
    }
    queue->size++;
    return true;
}

bool queue_dequeue(queue_t *queue, int *out_value) {
    queue_node_t *node;
    if (queue == NULL || queue->front == NULL) {
        return false;
    }
    node = queue->front;
    if (out_value != NULL) {
        *out_value = node->value;
    }
    queue->front = node->next;
    if (queue->front == NULL) {
        queue->back = NULL;
        queue->metrics.pointer_moves++;
    }
    queue->metrics.pointer_moves++;
    queue->size--;
    free(node);
    return true;
}

bool queue_peek(const queue_t *queue, int *out_value) {
    if (queue == NULL || queue->front == NULL) {
        return false;
    }
    if (out_value != NULL) {
        *out_value = queue->front->value;
    }
    return true;
}
