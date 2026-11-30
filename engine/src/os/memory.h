#ifndef OSIM_MEMORY_H
#define OSIM_MEMORY_H

#include "io/trace.h"

#include <stdbool.h>

enum { MEM_OPS = 128, MEM_REFS = 1024, MEM_FRAMES = 64, MEM_ORDERS = 13 };
typedef enum { MEM_FIRST, MEM_BEST, MEM_WORST, MEM_BUDDY, MEM_FIFO, MEM_LRU, MEM_OPTIMAL } mem_policy_t;
typedef struct { int pid, size; bool release; } mem_op_t;
typedef struct {
    int total, minimum, count, frames;
    mem_op_t operations[MEM_OPS];
    int pages[MEM_REFS];
} mem_input_t;

typedef struct { int address, size, pid, requested, node; } mem_block_t;
typedef struct {
    int total, free_units, largest_free, internal, failures, hits, faults;
} mem_metrics_t;
typedef struct {
    mem_block_t blocks[MEM_OPS * MEM_ORDERS + 1];
    int blocks_count;
    int frames[MEM_FRAMES], frame_count;
    int order[MEM_FRAMES], order_count;
    int free_addresses[MEM_OPS * MEM_ORDERS + 1], free_counts[MEM_ORDERS];
    int free_order_count;
    int pid, page, victim, slot, operation;
    mem_metrics_t metrics;
} mem_view_t;
typedef bool (*mem_observer_t)(const mem_view_t *, trace_event_t, const char *, void *);

bool memory_run(const mem_input_t *, mem_policy_t, mem_observer_t, void *, mem_metrics_t *);
const char *memory_policy_name(mem_policy_t);

#endif
