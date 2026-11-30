#ifndef OSIM_DS_GRAPH_H
#define OSIM_DS_GRAPH_H

#include <stdbool.h>
#include <stddef.h>

#include "metrics.h"

typedef struct graph_edge {
    size_t destination;
    struct graph_edge *next;
} graph_edge_t;

typedef struct {
    graph_edge_t **adjacency;
    size_t vertex_count;
    size_t edge_count;
    ds_metrics_t metrics;
} graph_t;

bool graph_init(graph_t *graph, size_t vertex_count);
void graph_destroy(graph_t *graph);
bool graph_add_edge(graph_t *graph, size_t source, size_t destination);
bool graph_remove_edge(graph_t *graph, size_t source, size_t destination);
bool graph_has_edge(graph_t *graph, size_t source, size_t destination);
const graph_edge_t *graph_neighbors(const graph_t *graph, size_t source);

#endif
