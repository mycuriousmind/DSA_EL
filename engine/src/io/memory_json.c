#include "module_json.h"
#include "os/memory.h"
#include "os/showdown.h"

#include <limits.h>

static bool power_of_two(int n) {
    return n > 0 && (n & (n - 1)) == 0;
}

static bool operations(const json_document_t *d, int input, mem_input_t *in) {
    int array = json_field(d, input, "requests");
    if (!json_is(d, array, JSON_ARRAY) || d->tokens[array].count > MEM_OPS) return false;
    for (int i = array + 1; i < d->tokens[array].next; i = d->tokens[i].next) {
        mem_op_t *op = &in->operations[in->count++];
        int kind = json_field(d, i, "op");
        if (!json_int(d, json_field(d, i, "pid"), 0, INT_MAX, &op->pid)) return false;
        if (json_equals(d, kind, "FREE")) {
            op->release = true;
        } else if (!json_equals(d, kind, "ALLOC") ||
                   !json_int(d, json_field(d, i, "size"), 1, INT_MAX, &op->size)) {
            return false;
        }
    }
    return true;
}

static void metrics(json_writer_t *w, const mem_metrics_t *m) {
    json_write(w, "{\"total\":%d,\"free_units\":%d,\"allocated_units\":%d,\"largest_free\":%d,"
               "\"internal_fragmentation\":%d,\"external_fragmentation\":%d,"
               "\"failures\":%d,\"hits\":%d,\"faults\":%d,\"hit_ratio\":%.9g}",
               m->total, m->free_units, m->total - m->free_units, m->largest_free, m->internal,
               m->free_units - m->largest_free, m->failures, m->hits, m->faults,
               m->hits + m->faults == 0 ? 0.0 : (double)m->hits / (m->hits + m->faults));
}

static bool snapshot(const mem_view_t *view, trace_event_t event, const char *message, void *ctx) {
    module_trace_t *trace = ctx;
    json_writer_t *w = trace->writer;
    module_step(trace, event, message);
    json_write(w, "{\"operation\":%d,\"pid\":", view->operation);
    json_nullable_int(w, view->pid);
    json_write(w, ",\"page\":");
    json_nullable_int(w, view->page);
    json_write(w, ",\"victim\":");
    json_nullable_int(w, view->victim);
    json_write(w, ",\"slot\":");
    json_nullable_int(w, view->slot);
    json_write(w, ",\"metrics\":");
    metrics(w, &view->metrics);
    json_write(w, ",\"frames\":");
    module_vector(w, view->frames, view->frame_count, true);
    json_write(w, ",\"order\":");
    module_vector(w, view->order, view->order_count, false);
    json_write(w, ",\"free_orders\":[");
    int position = 0;
    for (int order = 0; order < view->free_order_count; order++) {
        int count = view->free_counts[order];
        json_write(w, "%s{\"size\":%d,\"addresses\":", order == 0 ? "" : ",", 1 << order);
        module_vector(w, &view->free_addresses[position], count, false);
        json_write(w, "}");
        position += count;
    }
    json_write(w, "]");
    json_write(w, ",\"blocks\":[");
    for (int i = 0; i < view->blocks_count; i++) {
        mem_block_t b = view->blocks[i];
        json_write(w, "%s{\"address\":%d,\"size\":%d,\"requested\":%d,\"node\":%d,\"pid\":",
                   i == 0 ? "" : ",", b.address, b.size, b.requested, b.node);
        json_nullable_int(w, b.pid);
        json_write(w, "}");
    }
    json_write(w, "]}}");
    return !w->failed;
}

static bool comparisons(const mem_input_t *in, mem_policy_t first, json_writer_t *w) {
    for (int offset = 0; offset < 3; offset++) {
        mem_policy_t policy = (mem_policy_t)(first + offset);
        mem_metrics_t m;
        double start = monotonic_milliseconds();
        if (!memory_run(in, policy, NULL, NULL, &m)) return false;
        double elapsed = monotonic_milliseconds() - start;
        json_write(w, "%s{\"policy\":\"%s\",\"milliseconds\":%.9g,\"metrics\":",
                   offset == 0 ? "" : ",", memory_policy_name(policy), elapsed);
        metrics(w, &m);
        json_write(w, "}");
    }
    return true;
}

static bool belady(json_writer_t *w) {
    mem_input_t example = {.count = 12, .frames = 3, .pages = {1,2,3,4,1,2,5,1,2,3,4,5}};
    mem_metrics_t three, four;
    if (!memory_run(&example, MEM_FIFO, NULL, NULL, &three)) return false;
    example.frames = 4;
    if (!memory_run(&example, MEM_FIFO, NULL, NULL, &four)) return false;
    json_write(w, ",\"belady\":{\"frames\":[3,4],\"faults\":[%d,%d]}", three.faults, four.faults);
    return true;
}

const char *memory_json(const json_document_t *d, int action, int config, int input,
                        json_writer_t *w, const char **code) {
    mem_input_t in = {.minimum = 1};
    mem_policy_t policy;
    if (json_equals(d, action, "paging")) {
        int algorithm = json_field(d, config, "algorithm");
        if (algorithm < 0 || json_equals(d, algorithm, "FIFO")) policy = MEM_FIFO;
        else if (json_equals(d, algorithm, "LRU")) policy = MEM_LRU;
        else if (json_equals(d, algorithm, "OPTIMAL")) policy = MEM_OPTIMAL;
        else return "Expected FIFO, LRU, or OPTIMAL.";
        if (!json_int(d, json_field(d, input, "frames"), 1, MEM_FRAMES, &in.frames) ||
            !module_read_vector(d, json_field(d, input, "references"), in.pages, MEM_REFS, 0, INT_MAX, &in.count)) {
            return "Expected 1 to 64 frames and up to 1024 non-negative page references.";
        }
    } else {
        bool buddy = json_equals(d, action, "buddy");
        if (buddy) {
            policy = MEM_BUDDY;
        } else if (json_equals(d, action, "contiguous")) {
            int fit = json_field(d, config, "policy");
            if (fit < 0 || json_equals(d, fit, "FIRST")) policy = MEM_FIRST;
            else if (json_equals(d, fit, "BEST")) policy = MEM_BEST;
            else if (json_equals(d, fit, "WORST")) policy = MEM_WORST;
            else return "Expected FIRST, BEST, or WORST.";
        } else {
            return module_error(code, "UNKNOWN_ACTION", "Expected contiguous, buddy, or paging.");
        }
        if (!json_int(d, json_field(d, input, "total"), 1, buddy ? 4096 : INT_MAX, &in.total) ||
            !operations(d, input, &in)) {
            return "Expected a positive total and up to 128 valid allocation operations.";
        }
        if (buddy) {
            int minimum = json_field(d, config, "min_block");
            if ((minimum >= 0 && !json_int(d, minimum, 1, in.total, &in.minimum)) ||
                !power_of_two(in.total) || !power_of_two(in.minimum)) {
                return "Buddy total and minimum block must be powers of two, with total at most 4096.";
            }
        }
    }
    json_write(w, "{\"ok\":true,\"steps\":[");
    module_trace_t trace = {w, 0};
    mem_metrics_t m;
    if (!memory_run(&in, policy, snapshot, &trace, &m)) goto oom;
    json_write(w, "],\"result\":{\"policy\":\"%s\",\"comparison\":[", memory_policy_name(policy));
    if (policy != MEM_BUDDY && !comparisons(&in, policy <= MEM_WORST ? MEM_FIRST : MEM_FIFO, w)) goto oom;
    json_write(w, "]");
    if (policy >= MEM_FIFO && !belady(w)) goto oom;
    json_write(w, "},\"metrics\":");
    metrics(w, &m);
    json_write(w, ",\"error\":null}\n");
    return NULL;
oom:
    return module_error(code, "OUT_OF_MEMORY", "Could not allocate memory simulation state.");
}
