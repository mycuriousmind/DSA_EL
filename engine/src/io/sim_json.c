#include "sim_json.h"
#include "os/sim_core.h"
#include "os/showdown.h"

#include <limits.h>
#include <stdlib.h>

static bool field_int(const json_document_t *d, int object, const char *key,
                      int min, int max, int *out, bool optional) {
    int token = json_field(d, object, key);
    return (token < 0 && optional) || json_int(d, token, min, max, out);
}

static bool field_bool(const json_document_t *d, int object, const char *key, bool *out) {
    int token = json_field(d, object, key);
    if (token < 0) return true;
    if (json_is(d, token, JSON_TRUE) || json_is(d, token, JSON_FALSE)) {
        *out = json_is(d, token, JSON_TRUE);
        return true;
    }
    return false;
}

static bool algorithm(const json_document_t *d, int token, sim_algorithm_t *out) {
    if (token < 0) return true;
    for (int i = SIM_FCFS; i <= SIM_MLFQ; i++) {
        if (json_equals(d, token, sim_algorithm_name((sim_algorithm_t)i))) {
            *out = (sim_algorithm_t)i;
            return true;
        }
    }
    return false;
}

static bool policy(const json_document_t *d, int config, sim_request_t *r) {
    int quantum = 2;
    r->lower_is_higher = true;
    if (!algorithm(d, json_field(d, config, "algorithm"), &r->algorithm) ||
        !field_int(d, config, "quantum", 1, SIM_MAX_TIME, &quantum, true) ||
        !field_int(d, config, "context_switch_cost", 0, SIM_MAX_TIME, &r->cost, true) ||
        !field_int(d, config, "boost_interval", 0, SIM_MAX_TIME, &r->boost, true) ||
        !field_bool(d, config, "preemptive", &r->preemptive) ||
        !field_bool(d, config, "lower_is_higher", &r->lower_is_higher)) {
        return false;
    }
    r->levels = 1;
    r->policies[0] = (sim_policy_t){r->algorithm, quantum};
    if (r->algorithm != SIM_MLQ && r->algorithm != SIM_MLFQ) return true;
    bool feedback = r->algorithm == SIM_MLFQ;
    int array = json_field(d, config, feedback ? "quanta" : "queues");
    if (array < 0) {
        r->levels = feedback ? 3 : 2;
        r->policies[0] = (sim_policy_t){SIM_RR, feedback ? 2 : quantum};
        r->policies[1] = (sim_policy_t){feedback ? SIM_RR : SIM_FCFS, 4};
        r->policies[2] = (sim_policy_t){SIM_RR, 8};
        return true;
    }
    if (!json_is(d, array, JSON_ARRAY)) return false;
    r->levels = d->tokens[array].count;
    if (r->levels < 1 || r->levels > SIM_MAX_LEVELS) return false;
    int token = array + 1;
    for (int i = 0; i < r->levels; i++, token = d->tokens[token].next) {
        sim_policy_t *p = &r->policies[i];
        *p = (sim_policy_t){SIM_RR, quantum};
        if (feedback) {
            if (!json_int(d, token, 1, SIM_MAX_TIME, &p->quantum)) return false;
        } else {
            int kind = json_field(d, token, "algorithm");
            if (kind < 0 || !algorithm(d, kind, &p->algorithm) ||
                p->algorithm == SIM_SRTF || p->algorithm >= SIM_MLQ ||
                !field_int(d, token, "quantum", 1, SIM_MAX_TIME, &p->quantum, true)) return false;
        }
    }
    return true;
}

static bool read_process(const json_document_t *d, int token, process_input_t *p,
                         const sim_request_t *r, bool created) {
    int class_max = r->algorithm == SIM_MLQ ? r->levels - 1 : SIM_MAX_LEVELS - 1;
    int bursts = json_field(d, token, "bursts");
    if (!field_int(d, token, "pid", 0, INT_MAX, &p->pid, false) ||
        !field_int(d, token, "arrival", 0, SIM_MAX_TIME, &p->arrival, created) ||
        !field_int(d, token, "class", 0, class_max, &p->class_id, true) ||
        !field_int(d, token, "priority", -INT_MAX, INT_MAX, &p->priority, true) ||
        !json_is(d, bursts, JSON_ARRAY)) return false;
    p->count = d->tokens[bursts].count;
    if (p->count > SIM_MAX_BURSTS || p->count % 2 == 0) return false;
    int i = bursts + 1;
    for (int b = 0; b < p->count; b++, i = d->tokens[i].next) {
        if (!json_int(d, i, 0, SIM_MAX_TIME, &p->bursts[b])) return false;
    }
    return true;
}

static const char *read_input(const json_document_t *d, int input, sim_request_t *r) {
    int array = json_field(d, input, "processes");
    if (!json_is(d, array, JSON_ARRAY) || d->tokens[array].count > SIM_MAX_PROCESSES) {
        return "Expected a processes array with at most 64 entries.";
    }
    for (int i = array + 1; i < d->tokens[array].next; i = d->tokens[i].next) {
        process_input_t *p = &r->processes[r->process_count];
        if (!read_process(d, i, p, r, false)) return "Invalid process definition.";
        for (int j = 0; j < r->process_count; j++) {
            if (r->processes[j].pid == p->pid) return "Initial PIDs must be unique.";
        }
        r->process_count++;
    }
    array = json_field(d, input, "events");
    if (array < 0) return NULL;
    if (!json_is(d, array, JSON_ARRAY) || d->tokens[array].count > SIM_MAX_EVENTS) {
        return "Expected an events array with at most 128 entries.";
    }
    int creates = 0;
    for (int i = array + 1; i < d->tokens[array].next; i = d->tokens[i].next) {
        sim_event_t *e = &r->events[r->event_count++];
        int kind = json_field(d, i, "action");
        if (!field_int(d, i, "t", 0, SIM_MAX_TIME, &e->t, false)) return "Invalid script time.";
        if (json_equals(d, kind, "CREATE")) {
            e->action = SIM_CREATE;
            if (++creates + r->process_count > SIM_MAX_PROCESSES ||
                !read_process(d, json_field(d, i, "process"), &e->process, r, true)) {
                return "Invalid CREATE process or total process limit exceeded.";
            }
            e->process.arrival = e->t;
            e->pid = e->process.pid;
        } else if (!field_int(d, i, "pid", 0, INT_MAX, &e->pid, false)) {
            return "Invalid script PID.";
        } else if (json_equals(d, kind, "TERMINATE")) {
            e->action = SIM_TERMINATE;
        } else if (json_equals(d, kind, "SET_PRIORITY")) {
            e->action = SIM_SET_PRIORITY;
            if (!field_int(d, i, "priority", -INT_MAX, INT_MAX, &e->priority, false)) {
                return "Invalid script priority.";
            }
        } else {
            return "Unknown script action.";
        }
    }
    return NULL;
}

static void processes(json_writer_t *w, const sim_state_t *s) {
    json_write(w, "[");
    for (const pcb_t *p = s->head; p != NULL; p = p->next) {
        const process_input_t *in = &p->input;
        int waiting = p->waiting + (p->state == PCB_READY ? s->t - p->ready_since : 0);
        int io = p->io + (p->state == PCB_WAITING ? s->t - p->waiting_since : 0);
        json_write(w, "%s{\"pid\":%d,\"arrival\":%d,\"priority\":%d,\"class\":%d,\"bursts\":[",
                   p == s->head ? "" : ",", in->pid, in->arrival, in->priority, in->class_id);
        for (int i = 0; i < in->count; i++) {
            json_write(w, "%s%d", i == 0 ? "" : ",", in->bursts[i]);
        }
        json_write(w, "],\"burst_index\":%d,\"remaining\":%d,\"level\":%d,\"state\":\"%s\","
                   "\"cpu_time\":%d,\"io_time\":%d,\"waiting\":%d,\"turnaround\":",
                   p->burst, p->remaining, p->level, pcb_state_name(p->state), p->cpu, io, waiting);
        json_nullable_int(w, p->end < 0 ? -1 : p->end - in->arrival);
        json_write(w, ",\"response\":");
        json_nullable_int(w, p->response);
        json_write(w, ",\"termination\":%s}", p->end < 0 ? "null" :
                   p->killed ? "\"SCRIPT\"" : "\"COMPLETED\"");
    }
    json_write(w, "]");
}

typedef struct {
    json_writer_t *writer;
    bool first;
} number_list_t;

static void append_pid(int pid, void *context) {
    number_list_t *list = context;
    json_write(list->writer, "%s%d", list->first ? "" : ",", pid);
    list->first = false;
}

static void ready_pids(const sim_ready_t *q, number_list_t *list) {
    if (sim_uses_heap(q->policy.algorithm)) {
        for (size_t i = 0; i < q->heap.size; i++) append_pid(q->heap.items[i].value, list);
    } else if (q->policy.algorithm == SIM_RR) {
        for (size_t i = 0; i < q->ring.size; i++) {
            append_pid(q->ring.items[(q->ring.head + i) % q->ring.capacity], list);
        }
    } else {
        queue_visit(&q->fifo, append_pid, list);
    }
}

static void ready_layout(json_writer_t *w, const sim_ready_t *q, int level) {
    sim_algorithm_t kind = q->policy.algorithm;
    json_write(w, "%s{\"level\":%d,\"algorithm\":\"%s\",\"items\":[",
               level == 0 ? "" : ",", level, sim_algorithm_name(kind));
    number_list_t list = {w, true};
    ready_pids(q, &list);
    json_write(w, "]");
    if (kind == SIM_RR) {
        const cqueue_t *ring = &q->ring;
        json_write(w, ",\"head\":%zu,\"tail\":%zu,\"capacity\":%zu", ring->head, ring->tail, ring->capacity);
    } else if (sim_uses_heap(kind)) {
        json_write(w, ",\"heap\":[");
        for (size_t i = 0; i < q->heap.size; i++) {
            heap_item_t item = q->heap.items[i];
            json_write(w, "%s{\"pid\":%d,\"key\":%d,\"arrival\":%d}", i == 0 ? "" : ",",
                       item.value, item.key, item.tie);
        }
        json_write(w, "]");
    }
    json_write(w, "}");
}

typedef struct {
    json_writer_t *writer;
    bool first;
} trace_writer_t;

static bool snapshot(const sim_state_t *s, trace_event_t event, int pid,
                     const char *description, void *context) {
    trace_writer_t *trace = context;
    json_writer_t *w = trace->writer;
    json_write(w, "%s{\"t\":%d,\"event\":\"%s\",\"description\":",
               trace->first ? "" : ",", s->t, trace_event_name(event));
    trace->first = false;
    json_string(w, description);
    json_write(w, ",\"state\":{\"running\":");
    json_nullable_int(w, s->running == NULL ? -1 : s->running->input.pid);
    if (pid >= 0) json_write(w, ",\"pid\":%d", pid);
    json_write(w, ",\"ready\":[");
    number_list_t list = {w, true};
    for (int i = 0; i < s->levels; i++) ready_pids(&s->ready[i], &list);
    json_write(w, "],\"waiting\":[");
    list.first = true;
    queue_visit(&s->waiting, append_pid, &list);
    json_write(w, "],\"terminated\":[");
    list.first = true;
    queue_visit(&s->terminated, append_pid, &list);
    json_write(w, "],\"queues\":[");
    for (int i = 0; i < s->levels; i++) ready_layout(w, &s->ready[i], i);
    json_write(w, "],\"processes\":");
    processes(w, s);
    json_write(w, "}}");
    return !w->failed;
}

static double ratio(int numerator, int denominator) {
    return denominator == 0 ? 0.0 : (double)numerator / denominator;
}

static void sim_metrics(json_writer_t *w, const sim_state_t *s) {
    int terminated = 0, completed = 0, responses = 0, waiting = 0, turnaround = 0, response = 0;
    for (const pcb_t *p = s->head; p != NULL; p = p->next) {
        if (p->end >= 0) {
            terminated++;
            if (!p->killed) completed++;
            waiting += p->waiting;
            turnaround += p->end - p->input.arrival;
        }
        if (p->response >= 0) {
            responses++;
            response += p->response;
        }
    }
    json_write(w, "{\"makespan\":%d,\"busy_time\":%d,\"idle_time\":%d,"
               "\"context_switch_time\":%d,\"context_switches\":%d,\"preemptions\":%d,"
               "\"terminated\":%d,\"completed\":%d,\"average_waiting\":%.12g,"
               "\"average_turnaround\":%.12g,\"average_response\":%.12g,"
               "\"cpu_utilization\":%.12g,\"throughput\":%.12g}",
               s->t, s->busy, s->idle, s->switch_time, s->switches, s->preemptions,
               terminated, completed, ratio(waiting, terminated), ratio(turnaround, terminated),
               ratio(response, responses), ratio(s->busy, s->t), ratio(completed, s->t));
}

static void result(json_writer_t *w, const sim_request_t *r, const sim_state_t *s) {
    json_write(w, "],\"result\":{\"algorithm\":\"%s\",\"processes\":", sim_algorithm_name(r->algorithm));
    processes(w, s);
    json_write(w, ",\"gantt\":[");
    static const char *const kinds[] = {"PROCESS", "CS", "IDLE"};
    for (int i = 0; i < s->segments; i++) {
        const sim_segment_t *seg = &s->gantt[i];
        json_write(w, "%s{\"kind\":\"%s\",\"start\":%d,\"end\":%d", i == 0 ? "" : ",",
                   kinds[seg->kind], seg->start, seg->end);
        if (seg->kind == SIM_PROCESS) json_write(w, ",\"pid\":%d", seg->pid);
        json_write(w, "}");
    }
    json_write(w, "]},\"metrics\":");
    sim_metrics(w, s);
    json_write(w, ",\"error\":null}\n");
}

static sim_status_t compare(const sim_request_t *base, sim_state_t *state, json_writer_t *w) {
    json_write(w, "{\"ok\":true,\"steps\":[],\"result\":{\"comparison\":[");
    for (int i = SIM_FCFS; i <= SIM_MLFQ; i++) {
        sim_request_t r = *base;
        r.algorithm = (sim_algorithm_t)i;
        int quantum = base->policies[0].quantum;
        r.levels = 1;
        r.policies[0] = (sim_policy_t){r.algorithm, quantum};
        if (r.algorithm == SIM_MLQ) {
            r.levels = 2;
            r.policies[0] = (sim_policy_t){SIM_RR, quantum};
            r.policies[1] = (sim_policy_t){SIM_FCFS, quantum};
            for (int j = 0; j < r.process_count; j++) r.processes[j].class_id %= 2;
            for (int j = 0; j < r.event_count; j++) r.events[j].process.class_id %= 2;
        } else if (r.algorithm == SIM_MLFQ) {
            r.levels = 3;
            for (int j = 0; j < r.levels; j++) r.policies[j] = (sim_policy_t){SIM_RR, 2 << j};
        }
        double start = monotonic_milliseconds();
        sim_status_t status = sim_run(&r, state, NULL, NULL);
        double elapsed = monotonic_milliseconds() - start;
        if (status != SIM_OK) return status;
        json_write(w, "%s{\"algorithm\":\"%s\",\"milliseconds\":%.9g,\"metrics\":",
                   i == SIM_FCFS ? "" : ",", sim_algorithm_name(r.algorithm), elapsed);
        sim_metrics(w, state);
        json_write(w, "}");
    }
    json_write(w, "]},\"metrics\":{},\"error\":null}\n");
    return SIM_OK;
}

static int parse_state(const json_document_t *d, int token) {
    for (int i = PCB_NEW; i <= PCB_TERMINATED; i++) {
        if (json_equals(d, token, pcb_state_name((pcb_state_t)i))) return i;
    }
    return -1;
}

static const char *transition(const json_document_t *d, int input, json_writer_t *w) {
    int from = parse_state(d, json_field(d, input, "from"));
    int to = parse_state(d, json_field(d, input, "to"));
    if (from < 0 || to < 0) return "Expected valid from and to process states.";
    pcb_t pcb = {.state = (pcb_state_t)from};
    bool allowed = pcb_transition(&pcb, (pcb_state_t)to);
    json_write(w, "{\"ok\":true,\"result\":{\"allowed\":%s,\"state\":\"%s\"},\"metrics\":{},"
               "\"steps\":[{\"t\":0,\"event\":\"%s\",\"description\":\"%s\","
               "\"state\":{\"process_state\":\"%s\"}}],\"error\":null}\n",
               allowed ? "true" : "false", pcb_state_name(pcb.state),
               allowed ? "STATE_CHANGE" : "REQUEST_DENIED",
               allowed ? "Process changed state." : "Illegal process transition.",
               pcb_state_name(pcb.state));
    return NULL;
}

const char *sim_json(const json_document_t *d, int action, int config, int input,
                     bool process_module, json_writer_t *w, const char **code) {
    if (process_module && json_equals(d, action, "transition")) return transition(d, input, w);
    bool comparison = !process_module && json_equals(d, action, "compare");
    if (!comparison && !json_equals(d, action, "simulate")) {
        *code = "UNKNOWN_ACTION";
        return "Unsupported action for this module.";
    }
    sim_request_t request = {0};
    if (!policy(d, config, &request)) return "Invalid scheduling configuration.";
    const char *error = read_input(d, input, &request);
    if (error != NULL) return error;
    sim_state_t *state = malloc(sizeof(*state));
    if (state == NULL) {
        *code = "OUT_OF_MEMORY";
        return "Could not allocate simulation state.";
    }
    sim_status_t status;
    if (comparison) {
        status = compare(&request, state, w);
    } else {
        json_write(w, "{\"ok\":true,\"steps\":[");
        trace_writer_t trace = {w, true};
        status = sim_run(&request, state, snapshot, &trace);
        if (status == SIM_OK) result(w, &request, state);
    }
    free(state);
    switch (status) {
    case SIM_OK: return NULL;
    case SIM_LIMIT: return "Simulation exceeded the 10000-tick horizon.";
    case SIM_OOM: *code = "OUT_OF_MEMORY"; return "Could not allocate simulation or trace data.";
    case SIM_INTERNAL: *code = "INTERNAL_ERROR"; return "A simulator invariant failed.";
    }
    *code = "INTERNAL_ERROR";
    return "Unknown simulator status.";
}
