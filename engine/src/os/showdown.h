#ifndef OSIM_SHOWDOWN_H
#define OSIM_SHOWDOWN_H

#include "ds/metrics.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum { SHOW_QUEUE, SHOW_PRIORITY, SHOW_LRU } show_kind_t;
typedef struct {
    const char *name, *complexity;
    ds_metrics_t counters;
    uint64_t checksum;
    double milliseconds;
} show_result_t;

double monotonic_milliseconds(void);
bool showdown(show_kind_t, int size, uint32_t seed, show_result_t results[2]);

#endif
