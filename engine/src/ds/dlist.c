#include "dlist.h"

#include <stdlib.h>

void dlist_init(dlist_t *list) {
    if (list == NULL) {
        return;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0U;
    ds_metrics_reset(&list->metrics);
}

void dlist_destroy(dlist_t *list) {
    dlist_node_t *node;
    if (list == NULL) {
        return;
    }
    node = list->head;
    while (node != NULL) {
        dlist_node_t *next = node->next;
        free(node);
        node = next;
    }
    dlist_init(list);
}

dlist_node_t *dlist_push_front(dlist_t *list, int value) {
    dlist_node_t *node;
    if (list == NULL) {
        return NULL;
    }
    node = (dlist_node_t *)malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }
    node->value = value;
    node->previous = NULL;
    node->next = list->head;
    if (list->head != NULL) {
        list->head->previous = node;
    } else {
        list->tail = node;
    }
    list->head = node;
    list->size++;
    list->metrics.pointer_moves += 4U;
    return node;
}

dlist_node_t *dlist_find(dlist_t *list, int value) {
    dlist_node_t *node;
    if (list == NULL) {
        return NULL;
    }
    node = list->head;
    while (node != NULL) {
        list->metrics.node_visits++;
        list->metrics.comparisons++;
        if (node->value == value) {
            return node;
        }
        node = node->next;
        list->metrics.pointer_moves++;
    }
    return NULL;
}

bool dlist_move_front(dlist_t *list, dlist_node_t *node) {
    if (list == NULL || node == NULL) {
        return false;
    }
    if (list->head == node) {
        return true;
    }
    if (node->previous != NULL) {
        node->previous->next = node->next;
    }
    if (node->next != NULL) {
        node->next->previous = node->previous;
    } else {
        list->tail = node->previous;
    }
    node->previous = NULL;
    node->next = list->head;
    if (list->head != NULL) {
        list->head->previous = node;
    }
    list->head = node;
    list->metrics.pointer_moves += 6U;
    return true;
}

bool dlist_remove(dlist_t *list, dlist_node_t *node, int *out_value) {
    if (list == NULL || node == NULL || list->size == 0U) {
        return false;
    }
    if (node->previous != NULL) {
        node->previous->next = node->next;
    } else {
        list->head = node->next;
    }
    if (node->next != NULL) {
        node->next->previous = node->previous;
    } else {
        list->tail = node->previous;
    }
    if (out_value != NULL) {
        *out_value = node->value;
    }
    free(node);
    list->size--;
    list->metrics.pointer_moves += 2U;
    return true;
}

bool dlist_pop_back(dlist_t *list, int *out_value) {
    if (list == NULL || list->tail == NULL) {
        return false;
    }
    return dlist_remove(list, list->tail, out_value);
}
