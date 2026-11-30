#include "graph.h"

#include <stdint.h>
#include <stdlib.h>

bool graph_init(graph_t *graph, size_t vertex_count) {
    if (graph == NULL || vertex_count == 0U ||
        vertex_count > SIZE_MAX / sizeof(*graph->adjacency)) {
        return false;
    }
    graph->adjacency = (graph_edge_t **)calloc(vertex_count, sizeof(*graph->adjacency));
    if (graph->adjacency == NULL) {
        return false;
    }
    graph->vertex_count = vertex_count;
    graph->edge_count = 0U;
    ds_metrics_reset(&graph->metrics);
    return true;
}

void graph_destroy(graph_t *graph) {
    size_t vertex;
    if (graph == NULL) {
        return;
    }
    for (vertex = 0U; vertex < graph->vertex_count; vertex++) {
        graph_edge_t *edge = graph->adjacency[vertex];
        while (edge != NULL) {
            graph_edge_t *next = edge->next;
            free(edge);
            edge = next;
        }
    }
    free(graph->adjacency);
    graph->adjacency = NULL;
    graph->vertex_count = 0U;
    graph->edge_count = 0U;
    ds_metrics_reset(&graph->metrics);
}

bool graph_has_edge(graph_t *graph, size_t source, size_t destination) {
    graph_edge_t *edge;
    if (graph == NULL || source >= graph->vertex_count || destination >= graph->vertex_count) {
        return false;
    }
    edge = graph->adjacency[source];
    while (edge != NULL) {
        graph->metrics.node_visits++;
        graph->metrics.comparisons++;
        if (edge->destination == destination) {
            return true;
        }
        edge = edge->next;
        graph->metrics.pointer_moves++;
    }
    return false;
}

bool graph_add_edge(graph_t *graph, size_t source, size_t destination) {
    graph_edge_t *edge;
    if (graph == NULL || source >= graph->vertex_count || destination >= graph->vertex_count) {
        return false;
    }
    if (graph_has_edge(graph, source, destination)) {
        return true;
    }
    edge = (graph_edge_t *)malloc(sizeof(*edge));
    if (edge == NULL) {
        return false;
    }
    edge->destination = destination;
    edge->next = graph->adjacency[source];
    graph->adjacency[source] = edge;
    graph->edge_count++;
    graph->metrics.pointer_moves += 2U;
    return true;
}

bool graph_remove_edge(graph_t *graph, size_t source, size_t destination) {
    graph_edge_t *previous = NULL;
    graph_edge_t *edge;
    if (graph == NULL || source >= graph->vertex_count || destination >= graph->vertex_count) {
        return false;
    }
    edge = graph->adjacency[source];
    while (edge != NULL) {
        graph->metrics.node_visits++;
        graph->metrics.comparisons++;
        if (edge->destination == destination) {
            if (previous == NULL) {
                graph->adjacency[source] = edge->next;
            } else {
                previous->next = edge->next;
            }
            free(edge);
            graph->edge_count--;
            graph->metrics.pointer_moves++;
            return true;
        }
        previous = edge;
        edge = edge->next;
        graph->metrics.pointer_moves += 2U;
    }
    return false;
}

const graph_edge_t *graph_neighbors(const graph_t *graph, size_t source) {
    if (graph == NULL || source >= graph->vertex_count) {
        return NULL;
    }
    return graph->adjacency[source];
}
