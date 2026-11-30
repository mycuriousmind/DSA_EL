#ifndef OSIM_DEADLOCK_H
#define OSIM_DEADLOCK_H

#include "io/trace.h"

#include <stdbool.h>

enum { DL_LIMIT = 16, DL_VERTICES = 32, DL_EDGES = 512 };
typedef struct {
    int processes, resources;
    int available[DL_LIMIT];
    int allocation[DL_LIMIT][DL_LIMIT];
    int demand[DL_LIMIT][DL_LIMIT];
} dl_matrix_t;
typedef struct {
    bool safe;
    int work[DL_LIMIT], sequence[DL_LIMIT], count;
    bool finish[DL_LIMIT];
} dl_check_t;
typedef struct {
    int source, target, units;
    bool request;
} dl_edge_t;
typedef struct {
    dl_edge_t edges[DL_EDGES];
    int totals[DL_LIMIT], cycle[DL_VERTICES + 1], path[DL_VERTICES];
    int edge_count, cycle_count, path_count, current;
    bool multi_instance;
} dl_graph_t;
typedef struct {
    const dl_matrix_t *matrix;
    const dl_check_t *check;
    const dl_graph_t *graph;
    int pid;
} dl_view_t;
typedef bool (*dl_observer_t)(const dl_view_t *, trace_event_t, const char *, void *);
typedef enum { DL_TERMINATE_ONE, DL_TERMINATE_ALL, DL_PREEMPT } dl_strategy_t;

bool deadlock_graph(const dl_matrix_t *, dl_graph_t *, dl_observer_t, void *);
bool deadlock_check(const dl_matrix_t *, bool banker, dl_check_t *, dl_observer_t, void *);
bool banker_claim(dl_matrix_t *, int, const int *, dl_check_t *, const char **, dl_observer_t, void *);
bool deadlock_recover(dl_matrix_t *, const dl_check_t *, dl_strategy_t, int, int, int,
                      const char **, dl_observer_t, void *);

#endif
