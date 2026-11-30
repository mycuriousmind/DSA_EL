#define _POSIX_C_SOURCE 200809L
#include "showdown.h"
#include "ds/dlist.h"
#include "ds/hashtable.h"
#include "ds/heap.h"
#include "ds/queue.h"

#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

double monotonic_milliseconds(void) {
#ifdef _WIN32
    LARGE_INTEGER count, frequency;
    if (!QueryPerformanceFrequency(&frequency) || !QueryPerformanceCounter(&count)) return 0;
    return (double)count.QuadPart * 1000.0 / (double)frequency.QuadPart;
#else
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) return 0;
    return (double)time.tv_sec * 1000.0 + (double)time.tv_nsec / 1000000.0;
#endif
}

enum { WIDTH = 256, PAGE_RANGE = 512 };

static void consume(show_result_t *out, int value) {
    out->checksum = (out->checksum * UINT64_C(37) + (unsigned)value) % UINT64_C(2147483647);
}

static int next_key(uint32_t *seed) {
    *seed = *seed * UINT32_C(1664525) + UINT32_C(1013904223);
    return (int)(*seed >> 23U);
}

static bool queues(int count, bool linked, show_result_t *out) {
    int array[WIDTH], size = 0;
    queue_t queue;
    queue_init(&queue);
    bool ok = true;
    for (int i = 0; i < count && ok; i++) {
        if (size == WIDTH) {
            int value;
            if (linked) {
                ok = queue_dequeue(&queue, &value);
            } else {
                value = array[0];
                memmove(array, array + 1, (size_t)(size - 1) * sizeof(*array));
                out->counters.pointer_moves += (size_t)(size - 1);
            }
            if (ok) consume(out, value);
            size--;
        }
        if (!ok) break;
        if (linked) ok = queue_enqueue(&queue, i);
        else {
            array[size] = i;
            out->counters.pointer_moves++;
        }
        size++;
    }
    for (int i = 0; i < size && ok; i++) {
        int value;
        if (linked) ok = queue_dequeue(&queue, &value);
        else {
            value = array[0];
            memmove(array, array + 1, (size_t)(size - i - 1) * sizeof(*array));
            out->counters.pointer_moves += (size_t)(size - i - 1);
        }
        if (ok) consume(out, value);
    }
    if (linked) out->counters = queue.metrics;
    queue_destroy(&queue);
    return ok;
}

static bool precedes(heap_item_t a, heap_item_t b, ds_metrics_t *counters) {
    counters->comparisons++;
    if (a.key != b.key) return a.key < b.key;
    counters->comparisons++;
    return a.tie < b.tie;
}

static bool priorities(int count, bool binary, uint32_t seed, show_result_t *out) {
    heap_item_t array[WIDTH];
    heap_t heap = {0};
    if (binary && !heap_init(&heap, WIDTH)) return false;
    bool ok = true;
    for (int start = 0; start < count && ok; start += WIDTH) {
        int size = count - start > WIDTH ? WIDTH : count - start;
        for (int i = 0; i < size && ok; i++) {
            heap_item_t item = {start + i, next_key(&seed), start + i};
            if (binary) {
                ok = heap_push(&heap, item);
            } else {
                int j = i;
                while (j > 0 && precedes(array[j - 1], item, &out->counters)) {
                    array[j] = array[j - 1];
                    out->counters.pointer_moves++;
                    j--;
                }
                array[j] = item;
                out->counters.pointer_moves++;
            }
        }
        for (int i = 0; i < size && ok; i++) {
            heap_item_t item;
            if (binary) ok = heap_pop(&heap, &item);
            else item = array[size - i - 1];
            if (ok) consume(out, item.value);
        }
    }
    if (binary) out->counters = heap.metrics;
    heap_destroy(&heap);
    return ok;
}

static bool lru(int count, bool hashed, uint32_t seed, show_result_t *out) {
    dlist_t list;
    dlist_init(&list);
    hashtable_t table = {0};
    if (hashed && !hashtable_init(&table, WIDTH * 2)) return false;
    dlist_node_t *index[WIDTH] = {0};
    int pages[WIDTH] = {0};
    bool ok = true;
    for (int i = 0; i < count && ok; i++) {
        int page = next_key(&seed) % PAGE_RANGE, slot = -1;
        dlist_node_t *node;
        if (hashed) {
            node = hashtable_get(&table, page, &slot) ? index[slot] : NULL;
        } else {
            node = list.head;
            while (node != NULL) {
                list.metrics.node_visits++;
                list.metrics.comparisons++;
                if (pages[node->value] == page) break;
                node = node->next;
                list.metrics.pointer_moves++;
            }
        }
        if (node != NULL) {
            (void)dlist_move_front(&list, node);
            consume(out, page + PAGE_RANGE);
            continue;
        }
        if (list.size == WIDTH) {
            node = list.tail;
            slot = node->value;
            if (hashed) (void)hashtable_remove(&table, pages[slot], NULL);
            consume(out, pages[slot]);
            (void)dlist_move_front(&list, node);
        } else {
            slot = (int)list.size;
            node = dlist_push_front(&list, slot);
            index[slot] = node;
            consume(out, PAGE_RANGE * 2);
        }
        pages[slot] = page;
        ok = node != NULL && (!hashed || hashtable_put(&table, page, slot));
    }
    out->counters = (ds_metrics_t){
        list.metrics.comparisons + table.metrics.comparisons,
        list.metrics.swaps + table.metrics.swaps,
        list.metrics.pointer_moves + table.metrics.pointer_moves,
        list.metrics.node_visits + table.metrics.node_visits
    };
    dlist_destroy(&list);
    hashtable_destroy(&table);
    return ok;
}

bool showdown(show_kind_t kind, int size, uint32_t seed, show_result_t results[2]) {
    static const char *const names[][2] = {
        {"Shifting array queue", "Linked queue"}, {"Sorted array", "Binary heap"},
        {"Linked-list scan", "Hash table + doubly linked list"}
    };
    static const char *const complexity[][2] = {
        {"O(k) dequeue", "O(1) enqueue and dequeue"}, {"O(k) insert, O(1) extract", "O(log k) insert and extract"},
        {"O(k) lookup", "O(1) average lookup and update"}
    };
    for (int i = 0; i < 2; i++) {
        results[i] = (show_result_t){.name = names[kind][i], .complexity = complexity[kind][i]};
        double start = monotonic_milliseconds();
        bool ok = kind == SHOW_QUEUE ? queues(size, i != 0, &results[i]) :
                  kind == SHOW_PRIORITY ? priorities(size, i != 0, seed, &results[i]) :
                  lru(size, i != 0, seed, &results[i]);
        results[i].milliseconds = monotonic_milliseconds() - start;
        if (!ok) return false;
    }
    return true;
}
