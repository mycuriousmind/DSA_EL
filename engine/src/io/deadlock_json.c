#include "module_json.h"
#include "os/deadlock.h"

static bool read_matrix(const json_document_t *d, int token, int rows[][DL_LIMIT],
                        int resources, int *processes) {
    if (!json_is(d, token, JSON_ARRAY) || d->tokens[token].count < 1 ||
        d->tokens[token].count > DL_LIMIT) return false;
    *processes = d->tokens[token].count;
    int row = 0;
    for (int i = token + 1; i < d->tokens[token].next; i = d->tokens[i].next) {
        int width;
        if (!module_read_vector(d, i, rows[row++], DL_LIMIT, 0, 1000000, &width) ||
            width != resources) return false;
    }
    return true;
}

static bool read_input(const json_document_t *d, int input, bool banker, dl_matrix_t *m) {
    int rows;
    if (!module_read_vector(d, json_field(d, input, "available"), m->available,
                            DL_LIMIT, 0, 1000000, &m->resources) || m->resources < 1 ||
        !read_matrix(d, json_field(d, input, "allocation"), m->allocation, m->resources, &m->processes) ||
        !read_matrix(d, json_field(d, input, banker ? "max" : "request"), m->demand, m->resources, &rows) ||
        rows != m->processes) return false;
    if (banker) {
        for (int p = 0; p < m->processes; p++) {
            for (int r = 0; r < m->resources; r++) {
                if (m->allocation[p][r] > m->demand[p][r]) return false;
                m->demand[p][r] -= m->allocation[p][r];
            }
        }
    }
    return true;
}

static void matrix(json_writer_t *w, const dl_matrix_t *m) {
    json_write(w, "{\"available\":");
    module_vector(w, m->available, m->resources, false);
    json_write(w, ",\"allocation\":[");
    for (int p = 0; p < m->processes; p++) {
        if (p) json_write(w, ",");
        module_vector(w, m->allocation[p], m->resources, false);
    }
    json_write(w, "],\"demand\":[");
    for (int p = 0; p < m->processes; p++) {
        if (p) json_write(w, ",");
        module_vector(w, m->demand[p], m->resources, false);
    }
    json_write(w, "]}");
}

static void check(json_writer_t *w, const dl_check_t *c, const dl_matrix_t *m) {
    if (c == NULL) {
        json_write(w, "null");
        return;
    }
    int unfinished[DL_LIMIT], count = 0;
    json_write(w, "{\"safe\":%s,\"work\":", c->safe ? "true" : "false");
    module_vector(w, c->work, m->resources, false);
    json_write(w, ",\"finish\":[");
    for (int p = 0; p < m->processes; p++) {
        json_write(w, "%s%s", p == 0 ? "" : ",", c->finish[p] ? "true" : "false");
        if (!c->finish[p]) unfinished[count++] = p;
    }
    json_write(w, "],\"sequence\":");
    module_vector(w, c->sequence, c->count, false);
    json_write(w, ",\"unfinished\":");
    module_vector(w, unfinished, count, false);
    json_write(w, "}");
}

static void graph_state(json_writer_t *w, const dl_graph_t *g) {
    json_write(w, "{\"current\":");
    json_nullable_int(w, g->current);
    json_write(w, ",\"path\":");
    module_vector(w, g->path, g->path_count, false);
    json_write(w, ",\"cycle\":");
    module_vector(w, g->cycle, g->cycle_count, false);
    json_write(w, "}");
}

static void graph(json_writer_t *w, const dl_graph_t *g, const dl_matrix_t *m) {
    const char *meaning = g->cycle_count == 0 ? "No graph cycle found." :
        g->multi_instance ? "With multiple instances, a cycle only suggests possible deadlock. Use the matrix result." :
                            "With single-instance resources, the cycle indicates deadlock.";
    json_write(w, "{\"processes\":%d,\"totals\":", m->processes);
    module_vector(w, g->totals, m->resources, false);
    json_write(w, ",\"cycle\":");
    module_vector(w, g->cycle, g->cycle_count, false);
    json_write(w, ",\"interpretation\":");
    json_string(w, meaning);
    json_write(w, ",\"multi_instance\":%s,\"edges\":[", g->multi_instance ? "true" : "false");
    for (int i = 0; i < g->edge_count; i++) {
        dl_edge_t e = g->edges[i];
        json_write(w, "%s{\"source\":%d,\"target\":%d,\"units\":%d,\"request\":%s}",
                   i == 0 ? "" : ",", e.source, e.target, e.units, e.request ? "true" : "false");
    }
    json_write(w, "]}");
}

static bool snapshot(const dl_view_t *view, trace_event_t event, const char *message, void *context) {
    module_trace_t *trace = context;
    json_writer_t *w = trace->writer;
    module_step(trace, event, message);
    json_write(w, "{\"pid\":");
    json_nullable_int(w, view->pid);
    json_write(w, ",\"matrix\":");
    matrix(w, view->matrix);
    json_write(w, ",\"check\":");
    check(w, view->check, view->matrix);
    json_write(w, ",\"graph\":");
    if (view->graph != NULL) graph_state(w, view->graph);
    else json_write(w, "null");
    json_write(w, "}}");
    return !w->failed;
}

static bool read_recovery(const json_document_t *d, int token, const dl_matrix_t *m,
                           dl_strategy_t *strategy, int *pid, int *resource, int *amount) {
    int kind = json_field(d, token, "strategy"), victim = json_field(d, token, "pid");
    if (json_equals(d, kind, "TERMINATE_ALL")) {
        *strategy = DL_TERMINATE_ALL;
        return true;
    }
    if (victim >= 0 && !json_int(d, victim, 0, m->processes - 1, pid)) return false;
    if (json_equals(d, kind, "TERMINATE_ONE")) {
        *strategy = DL_TERMINATE_ONE;
        return true;
    }
    *strategy = DL_PREEMPT;
    return json_equals(d, kind, "PREEMPT") &&
           json_int(d, json_field(d, token, "resource"), 0, m->resources - 1, resource) &&
           json_int(d, json_field(d, token, "amount"), 1, 1000000, amount);
}

const char *deadlock_json(const json_document_t *d, int action, int input,
                          json_writer_t *w, const char **code) {
    bool banker = json_equals(d, action, "banker");
    bool recover = json_equals(d, action, "recover");
    if (!banker && !recover && !json_equals(d, action, "detect")) {
        return module_error(code, "UNKNOWN_ACTION", "Expected detect, banker, or recover.");
    }
    dl_matrix_t initial = {0};
    if (!read_input(d, input, banker, &initial)) {
        return "Expected compatible 1 to 16 column matrices with non-negative units and Allocation <= Max for Banker.";
    }
    int claim = banker ? json_field(d, input, "claim") : -1;
    int claim_pid = -1, units[DL_LIMIT], width;
    if (claim >= 0 && (!json_int(d, json_field(d, claim, "pid"), 0, initial.processes - 1, &claim_pid) ||
        !module_read_vector(d, json_field(d, claim, "resources"), units, DL_LIMIT, 0, 1000000, &width) ||
        width != initial.resources)) return "Expected a valid claim PID and resource vector.";
    dl_strategy_t strategy = DL_TERMINATE_ONE;
    int victim = -1, resource = 0, amount = 0;
    if (recover && !read_recovery(d, json_field(d, input, "recovery"), &initial,
                                  &strategy, &victim, &resource, &amount)) {
        return "Expected a valid recovery strategy, victim, resource, and amount.";
    }
    json_write(w, "{\"ok\":true,\"steps\":[");
    module_trace_t trace = {w, 0};
    dl_check_t before, after;
    dl_graph_t g;
    dl_matrix_t current = initial;
    const char *reason = NULL;
    if ((!banker && !deadlock_graph(&initial, &g, snapshot, &trace)) ||
        !deadlock_check(&initial, banker, &before, snapshot, &trace)) goto oom;
    after = before;
    if (claim >= 0 && !banker_claim(&current, claim_pid, units, &after, &reason, snapshot, &trace)) goto oom;
    if (recover && (!deadlock_recover(&current, &before, strategy, victim, resource, amount,
                                       &reason, snapshot, &trace) ||
                    !deadlock_check(&current, false, &after, snapshot, &trace))) goto oom;
    json_write(w, "],\"result\":{\"before\":{\"matrix\":");
    matrix(w, &initial);
    json_write(w, ",\"check\":");
    check(w, &before, &initial);
    json_write(w, "},\"after\":{\"matrix\":");
    matrix(w, &current);
    json_write(w, ",\"check\":");
    check(w, &after, &current);
    json_write(w, "},\"reason\":");
    if (reason != NULL) json_string(w, reason);
    else json_write(w, "null");
    json_write(w, ",\"applied\":%s,\"graph\":", claim < 0 && !recover ? "null" :
               reason == NULL ? "true" : "false");
    if (!banker) graph(w, &g, &initial);
    else json_write(w, "null");
    int unfinished = 0;
    for (int p = 0; p < current.processes; p++) if (!after.finish[p]) unfinished++;
    json_write(w, "},\"metrics\":{\"safe\":%s,\"unfinished\":%d},\"error\":null}\n",
               after.safe ? "true" : "false", unfinished);
    return NULL;
oom:
    return module_error(code, "OUT_OF_MEMORY", "Could not allocate deadlock simulation state.");
}
