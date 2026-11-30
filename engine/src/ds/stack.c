#include "stack.h"

#include <stdint.h>
#include <stdlib.h>

bool stack_init(stack_t *stack, size_t initial_capacity) {
    if (stack == NULL) {
        return false;
    }
    if (initial_capacity == 0U) {
        initial_capacity = 4U;
    }
    if (initial_capacity > SIZE_MAX / sizeof(int)) {
        return false;
    }
    stack->items = (int *)malloc(initial_capacity * sizeof(*stack->items));
    if (stack->items == NULL) {
        return false;
    }
    stack->size = 0U;
    stack->capacity = initial_capacity;
    ds_metrics_reset(&stack->metrics);
    return true;
}

void stack_destroy(stack_t *stack) {
    if (stack == NULL) {
        return;
    }
    free(stack->items);
    stack->items = NULL;
    stack->size = 0U;
    stack->capacity = 0U;
    ds_metrics_reset(&stack->metrics);
}

bool stack_push(stack_t *stack, int value) {
    if (stack == NULL || stack->items == NULL) {
        return false;
    }
    if (stack->size == stack->capacity) {
        size_t next_capacity;
        int *next_items;
        if (stack->capacity > SIZE_MAX / 2U / sizeof(*stack->items)) {
            return false;
        }
        next_capacity = stack->capacity * 2U;
        next_items = (int *)realloc(stack->items, next_capacity * sizeof(*stack->items));
        if (next_items == NULL) {
            return false;
        }
        stack->items = next_items;
        stack->capacity = next_capacity;
        stack->metrics.pointer_moves++;
    }
    stack->items[stack->size] = value;
    stack->size++;
    stack->metrics.pointer_moves++;
    return true;
}

bool stack_pop(stack_t *stack, int *out_value) {
    if (stack == NULL || stack->size == 0U) {
        return false;
    }
    stack->size--;
    if (out_value != NULL) {
        *out_value = stack->items[stack->size];
    }
    stack->metrics.pointer_moves++;
    return true;
}

bool stack_peek(const stack_t *stack, int *out_value) {
    if (stack == NULL || stack->size == 0U) {
        return false;
    }
    if (out_value != NULL) {
        *out_value = stack->items[stack->size - 1U];
    }
    return true;
}
