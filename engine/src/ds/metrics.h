#ifndef OSIM_DS_METRICS_H
#define OSIM_DS_METRICS_H

#include <stddef.h>

typedef struct {
    size_t comparisons;
    size_t swaps;
    size_t pointer_moves;
    size_t node_visits;
} ds_metrics_t;

static inline void ds_metrics_reset(ds_metrics_t *metrics) {
    if (metrics != NULL) {
        metrics->comparisons = 0U;
        metrics->swaps = 0U;
        metrics->pointer_moves = 0U;
        metrics->node_visits = 0U;
    }
}

#endif
