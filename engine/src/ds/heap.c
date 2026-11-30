#include "heap.h"

#include <stdint.h>
#include <stdlib.h>

static bool item_less(heap_t *heap, heap_item_t left, heap_item_t right) {
    heap->metrics.comparisons++;
    if (left.key != right.key) {
        return left.key < right.key;
    }
    heap->metrics.comparisons++;
    if (left.tie != right.tie) {
        return left.tie < right.tie;
    }
    heap->metrics.comparisons++;
    return left.value < right.value;
}

static bool item_less_const(heap_item_t left, heap_item_t right) {
    if (left.key != right.key) {
        return left.key < right.key;
    }
    if (left.tie != right.tie) {
        return left.tie < right.tie;
    }
    return left.value < right.value;
}

static void swap_items(heap_t *heap, size_t left, size_t right) {
    heap_item_t temporary = heap->items[left];
    heap->items[left] = heap->items[right];
    heap->items[right] = temporary;
    heap->metrics.swaps++;
    heap->metrics.pointer_moves += 3U;
}

bool heap_init(heap_t *heap, size_t initial_capacity) {
    if (heap == NULL) {
        return false;
    }
    if (initial_capacity == 0U) {
        initial_capacity = 8U;
    }
    if (initial_capacity > SIZE_MAX / sizeof(*heap->items)) {
        return false;
    }
    heap->items = (heap_item_t *)malloc(initial_capacity * sizeof(*heap->items));
    if (heap->items == NULL) {
        return false;
    }
    heap->size = 0U;
    heap->capacity = initial_capacity;
    ds_metrics_reset(&heap->metrics);
    return true;
}

void heap_destroy(heap_t *heap) {
    if (heap == NULL) {
        return;
    }
    free(heap->items);
    heap->items = NULL;
    heap->size = 0U;
    heap->capacity = 0U;
    ds_metrics_reset(&heap->metrics);
}

bool heap_push(heap_t *heap, heap_item_t item) {
    size_t index;
    if (heap == NULL || heap->items == NULL) {
        return false;
    }
    if (heap->size == heap->capacity) {
        size_t next_capacity;
        heap_item_t *next_items;
        if (heap->capacity > SIZE_MAX / 2U / sizeof(*heap->items)) {
            return false;
        }
        next_capacity = heap->capacity * 2U;
        next_items = (heap_item_t *)realloc(heap->items,
                                             next_capacity * sizeof(*heap->items));
        if (next_items == NULL) {
            return false;
        }
        heap->items = next_items;
        heap->capacity = next_capacity;
        heap->metrics.pointer_moves++;
    }
    index = heap->size;
    heap->items[index] = item;
    heap->size++;
    heap->metrics.pointer_moves++;
    while (index > 0U) {
        size_t parent = (index - 1U) / 2U;
        if (!item_less(heap, heap->items[index], heap->items[parent])) {
            break;
        }
        swap_items(heap, index, parent);
        index = parent;
    }
    return true;
}

bool heap_pop(heap_t *heap, heap_item_t *out_item) {
    size_t index = 0U;
    if (heap == NULL || heap->size == 0U) {
        return false;
    }
    if (out_item != NULL) {
        *out_item = heap->items[0];
    }
    heap->size--;
    if (heap->size == 0U) {
        return true;
    }
    heap->items[0] = heap->items[heap->size];
    heap->metrics.pointer_moves++;
    for (;;) {
        size_t left = index * 2U + 1U;
        size_t right = left + 1U;
        size_t smallest = index;
        if (left < heap->size && item_less(heap, heap->items[left], heap->items[smallest])) {
            smallest = left;
        }
        if (right < heap->size && item_less(heap, heap->items[right], heap->items[smallest])) {
            smallest = right;
        }
        if (smallest == index) {
            break;
        }
        swap_items(heap, index, smallest);
        index = smallest;
    }
    return true;
}

bool heap_peek(const heap_t *heap, heap_item_t *out_item) {
    if (heap == NULL || heap->size == 0U) {
        return false;
    }
    if (out_item != NULL) {
        *out_item = heap->items[0];
    }
    return true;
}

bool heap_is_valid(const heap_t *heap) {
    size_t index;
    if (heap == NULL) {
        return false;
    }
    for (index = 1U; index < heap->size; index++) {
        size_t parent = (index - 1U) / 2U;
        if (item_less_const(heap->items[index], heap->items[parent])) {
            return false;
        }
    }
    return true;
}
