#ifndef OSIM_DS_STACK_H
#define OSIM_DS_STACK_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct {
    int *items;
    size_t size;
    size_t capacity;
    ds_metrics_t metrics;
} stack_t;

bool stack_init(stack_t *stack, size_t initial_capacity);
void stack_destroy(stack_t *stack);
bool stack_push(stack_t *stack, int value);
bool stack_pop(stack_t *stack, int *out_value);
bool stack_peek(const stack_t *stack, int *out_value);

#endif
