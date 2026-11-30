#include "list.h"

#include <stdlib.h>

void list_init(list_t *list) {
    if (list == NULL) {
        return;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0U;
    ds_metrics_reset(&list->metrics);
}

void list_destroy(list_t *list) {
    list_node_t *node;
    if (list == NULL) {
        return;
    }
    node = list->head;
    while (node != NULL) {
        list_node_t *next = node->next;
        free(node);
        node = next;
    }
    list_init(list);
}

bool list_push_front(list_t *list, int value) {
    list_node_t *node;
    if (list == NULL) {
        return false;
    }
    node = (list_node_t *)malloc(sizeof(*node));
    if (node == NULL) {
        return false;
    }
    node->value = value;
    node->next = list->head;
    list->head = node;
    list->metrics.pointer_moves += 2U;
    if (list->tail == NULL) {
        list->tail = node;
        list->metrics.pointer_moves++;
    }
    list->size++;
    return true;
}

bool list_push_back(list_t *list, int value) {
    list_node_t *node;
    if (list == NULL) {
        return false;
    }
    node = (list_node_t *)malloc(sizeof(*node));
    if (node == NULL) {
        return false;
    }
    node->value = value;
    node->next = NULL;
    if (list->tail == NULL) {
        list->head = node;
        list->tail = node;
        list->metrics.pointer_moves += 2U;
    } else {
        list->tail->next = node;
        list->tail = node;
        list->metrics.pointer_moves += 2U;
    }
    list->size++;
    return true;
}

bool list_remove_first(list_t *list, int value) {
    list_node_t *previous = NULL;
    list_node_t *current;
    if (list == NULL) {
        return false;
    }
    current = list->head;
    while (current != NULL) {
        list->metrics.node_visits++;
        list->metrics.comparisons++;
        if (current->value == value) {
            if (previous == NULL) {
                list->head = current->next;
            } else {
                previous->next = current->next;
            }
            if (list->tail == current) {
                list->tail = previous;
            }
            list->metrics.pointer_moves += 2U;
            free(current);
            list->size--;
            return true;
        }
        previous = current;
        current = current->next;
        list->metrics.pointer_moves += 2U;
    }
    return false;
}

bool list_find(list_t *list, int value, int *out_value) {
    list_node_t *node;
    if (list == NULL) {
        return false;
    }
    node = list->head;
    while (node != NULL) {
        list->metrics.node_visits++;
        list->metrics.comparisons++;
        if (node->value == value) {
            if (out_value != NULL) {
                *out_value = node->value;
            }
            return true;
        }
        node = node->next;
        list->metrics.pointer_moves++;
    }
    return false;
}
