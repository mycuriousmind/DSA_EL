#include "module_json.h"
#include "os/showdown.h"

#include <inttypes.h>
#include <limits.h>

bool module_read_vector(const json_document_t *doc, int token, int *out, int limit,
                         int min, int max, int *count) {
    if (!json_is(doc, token, JSON_ARRAY) || doc->tokens[token].count > limit) return false;
    *count = doc->tokens[token].count;
    int item = token + 1;
    for (int i = 0; i < *count; i++, item = doc->tokens[item].next) {
        if (!json_int(doc, item, min, max, &out[i])) return false;
    }
    return true;
}

void module_vector(json_writer_t *w, const int *values, int count, bool nullable) {
    json_write(w, "[");
    for (int i = 0; i < count; i++) {
        if (i != 0) json_write(w, ",");
        if (nullable) json_nullable_int(w, values[i]);
        else json_write(w, "%d", values[i]);
    }
    json_write(w, "]");
}

void module_step(module_trace_t *trace, trace_event_t event, const char *description) {
    json_writer_t *w = trace->writer;
    json_write(w, "%s{\"t\":%d,\"event\":\"%s\",\"description\":",
               trace->steps == 0 ? "" : ",", trace->steps, trace_event_name(event));
    trace->steps++;
    json_string(w, description);
    json_write(w, ",\"state\":");
}

const char *module_error(const char **code, const char *type, const char *message) {
    *code = type;
    return message;
}

static void show_row(json_writer_t *w, const show_result_t *row) {
    ds_metrics_t counts = row->counters;
    json_write(w, "{\"name\":\"%s\",\"complexity\":\"%s\",\"milliseconds\":%.9g,"
               "\"checksum\":%" PRIu64 ",\"comparisons\":%zu,\"swaps\":%zu,"
               "\"pointer_moves\":%zu,\"node_visits\":%zu,\"operations\":%zu}",
               row->name, row->complexity, row->milliseconds, row->checksum,
               counts.comparisons, counts.swaps, counts.pointer_moves, counts.node_visits,
               counts.comparisons + counts.swaps + counts.pointer_moves + counts.node_visits);
}

static void show_point(json_writer_t *w, int size, const show_result_t rows[2]) {
    json_write(w, "{\"n\":%d,\"implementations\":[", size);
    show_row(w, &rows[0]);
    json_write(w, ",");
    show_row(w, &rows[1]);
    json_write(w, "]}");
}

const char *showdown_json(const json_document_t *doc, int action, int input,
                          json_writer_t *w, const char **code) {
    if (!json_equals(doc, action, "showdown")) {
        return module_error(code, "UNKNOWN_ACTION", "Expected the showdown action.");
    }
    int kind_token = json_field(doc, input, "kind"), size;
    show_kind_t kind;
    if (json_equals(doc, kind_token, "QUEUE")) kind = SHOW_QUEUE;
    else if (json_equals(doc, kind_token, "PRIORITY")) kind = SHOW_PRIORITY;
    else if (json_equals(doc, kind_token, "LRU")) kind = SHOW_LRU;
    else return "Expected QUEUE, PRIORITY, or LRU.";
    if (!json_int(doc, json_field(doc, input, "n"), 1, 100000, &size)) {
        return "Workload size must be between 1 and 100000.";
    }
    int seed_token = json_field(doc, input, "seed"), seed = 1;
    if (seed_token >= 0 && !json_int(doc, seed_token, 0, INT_MAX, &seed)) {
        return "Benchmark seed must be a non-negative integer.";
    }
    int sizes[4], count = 0;
    for (int n = 100; n < size && n <= 10000; n *= 10) sizes[count++] = n;
    sizes[count++] = size;
    show_result_t rows[4][2];
    for (int i = 0; i < count; i++) {
        if (!showdown(kind, sizes[i], (uint32_t)seed, rows[i])) {
            return module_error(code, "OUT_OF_MEMORY", "Could not allocate benchmark structures.");
        }
        if (rows[i][0].checksum != rows[i][1].checksum) {
            return module_error(code, "INTERNAL_ERROR", "The implementations returned different results.");
        }
    }
    json_write(w, "{\"ok\":true,\"steps\":[");
    module_trace_t trace = {w, 0};
    for (int i = 0; i < count; i++) {
        module_step(&trace, TRACE_SHOWDOWN_OPERATION, "Both structures completed the same workload.");
        show_point(w, sizes[i], rows[i]);
        json_write(w, "}");
    }
    json_write(w, "],\"result\":{\"points\":[");
    for (int i = 0; i < count; i++) {
        if (i) json_write(w, ",");
        show_point(w, sizes[i], rows[i]);
    }
    json_write(w, "]},\"metrics\":{\"workload_size\":%d,\"working_set_limit\":256},\"error\":null}\n", size);
    return NULL;
}
