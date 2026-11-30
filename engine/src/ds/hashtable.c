#include "hashtable.h"

#include <stdint.h>
#include <stdlib.h>

struct hash_entry {
    int key;
    int value;
    struct hash_entry *next;
};

static size_t hash_key(int key, size_t capacity) {
    uint32_t value = (uint32_t)key;
    value ^= value >> 16U;
    value *= UINT32_C(0x7feb352d);
    value ^= value >> 15U;
    return (size_t)value % capacity;
}

static bool rehash(hashtable_t *table, size_t next_capacity) {
    hash_entry_t **next_buckets;
    size_t index;
    if (next_capacity > SIZE_MAX / sizeof(*next_buckets)) {
        return false;
    }
    next_buckets = (hash_entry_t **)calloc(next_capacity, sizeof(*next_buckets));
    if (next_buckets == NULL) {
        return false;
    }
    for (index = 0U; index < table->capacity; index++) {
        hash_entry_t *entry = table->buckets[index];
        while (entry != NULL) {
            hash_entry_t *next = entry->next;
            size_t destination = hash_key(entry->key, next_capacity);
            entry->next = next_buckets[destination];
            next_buckets[destination] = entry;
            table->metrics.pointer_moves += 2U;
            entry = next;
        }
    }
    free(table->buckets);
    table->buckets = next_buckets;
    table->capacity = next_capacity;
    return true;
}

bool hashtable_init(hashtable_t *table, size_t initial_capacity) {
    if (table == NULL) {
        return false;
    }
    if (initial_capacity < 4U) {
        initial_capacity = 4U;
    }
    if (initial_capacity > SIZE_MAX / sizeof(*table->buckets)) {
        return false;
    }
    table->buckets = (hash_entry_t **)calloc(initial_capacity, sizeof(*table->buckets));
    if (table->buckets == NULL) {
        return false;
    }
    table->capacity = initial_capacity;
    table->size = 0U;
    ds_metrics_reset(&table->metrics);
    return true;
}

void hashtable_destroy(hashtable_t *table) {
    size_t index;
    if (table == NULL) {
        return;
    }
    for (index = 0U; index < table->capacity; index++) {
        hash_entry_t *entry = table->buckets[index];
        while (entry != NULL) {
            hash_entry_t *next = entry->next;
            free(entry);
            entry = next;
        }
    }
    free(table->buckets);
    table->buckets = NULL;
    table->capacity = 0U;
    table->size = 0U;
    ds_metrics_reset(&table->metrics);
}

bool hashtable_put(hashtable_t *table, int key, int value) {
    size_t index;
    hash_entry_t *entry;
    if (table == NULL || table->buckets == NULL) {
        return false;
    }
    index = hash_key(key, table->capacity);
    entry = table->buckets[index];
    while (entry != NULL) {
        table->metrics.node_visits++;
        table->metrics.comparisons++;
        if (entry->key == key) {
            entry->value = value;
            return true;
        }
        entry = entry->next;
        table->metrics.pointer_moves++;
    }
    if (table->size + 1U > (table->capacity * 3U) / 4U) {
        if (table->capacity > SIZE_MAX / 2U || !rehash(table, table->capacity * 2U)) {
            return false;
        }
        index = hash_key(key, table->capacity);
    }
    entry = (hash_entry_t *)malloc(sizeof(*entry));
    if (entry == NULL) {
        return false;
    }
    entry->key = key;
    entry->value = value;
    entry->next = table->buckets[index];
    table->buckets[index] = entry;
    table->size++;
    table->metrics.pointer_moves += 2U;
    return true;
}

bool hashtable_get(hashtable_t *table, int key, int *out_value) {
    hash_entry_t *entry;
    if (table == NULL || table->buckets == NULL) {
        return false;
    }
    entry = table->buckets[hash_key(key, table->capacity)];
    while (entry != NULL) {
        table->metrics.node_visits++;
        table->metrics.comparisons++;
        if (entry->key == key) {
            if (out_value != NULL) {
                *out_value = entry->value;
            }
            return true;
        }
        entry = entry->next;
        table->metrics.pointer_moves++;
    }
    return false;
}

bool hashtable_remove(hashtable_t *table, int key, int *out_value) {
    size_t index;
    hash_entry_t *previous = NULL;
    hash_entry_t *entry;
    if (table == NULL || table->buckets == NULL) {
        return false;
    }
    index = hash_key(key, table->capacity);
    entry = table->buckets[index];
    while (entry != NULL) {
        table->metrics.node_visits++;
        table->metrics.comparisons++;
        if (entry->key == key) {
            if (previous == NULL) {
                table->buckets[index] = entry->next;
            } else {
                previous->next = entry->next;
            }
            if (out_value != NULL) {
                *out_value = entry->value;
            }
            free(entry);
            table->size--;
            table->metrics.pointer_moves++;
            return true;
        }
        previous = entry;
        entry = entry->next;
        table->metrics.pointer_moves += 2U;
    }
    return false;
}
