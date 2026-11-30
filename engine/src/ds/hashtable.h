#ifndef OSIM_DS_HASHTABLE_H
#define OSIM_DS_HASHTABLE_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct hash_entry hash_entry_t;

typedef struct {
    hash_entry_t **buckets;
    size_t capacity;
    size_t size;
    ds_metrics_t metrics;
} hashtable_t;

bool hashtable_init(hashtable_t *table, size_t initial_capacity);
void hashtable_destroy(hashtable_t *table);
bool hashtable_put(hashtable_t *table, int key, int value);
bool hashtable_get(hashtable_t *table, int key, int *out_value);
bool hashtable_remove(hashtable_t *table, int key, int *out_value);

#endif
