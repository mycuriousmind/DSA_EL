#include "deadlock.h"
#include "ds/cqueue.h"
#include "ds/graph.h"
#include "ds/stack.h"

static bool emit(dl_observer_t observer, void *context, dl_view_t view,
                 trace_event_t event, const char *message) {
    return observer == NULL || observer(&view, event, message, context);
}

static bool edge(graph_t *graph, dl_graph_t *out, int from, int to, int units, bool request) {
    if (!graph_add_edge(graph, (size_t)from, (size_t)to)) return false;
    out->edges[out->edge_count++] = (dl_edge_t){from, to, units, request};
    return true;
}

static bool build_graph(const dl_matrix_t *m, graph_t *graph, dl_graph_t *out) {
    for (int r = 0; r < m->resources; r++) {
        int vertex = m->processes + r;
        out->totals[r] = m->available[r];
        for (int p = 0; p < m->processes; p++) {
            int held = m->allocation[p][r], requested = m->demand[p][r];
            out->totals[r] += held;
            if (held && !edge(graph, out, vertex, p, held, false)) return false;
            if (requested && !edge(graph, out, p, vertex, requested, true)) return false;
        }
        if (out->totals[r] > 1) out->multi_instance = true;
    }
    return true;
}

static bool graph_emit(dl_observer_t observer, void *context, const dl_matrix_t *m,
                       dl_graph_t *out, const stack_t *stack, int current,
                       trace_event_t event, const char *message) {
    out->path_count = (int)stack->size;
    for (int i = 0; i < out->path_count; i++) out->path[i] = stack->items[i];
    out->current = current;
    return emit(observer, context, (dl_view_t){m, NULL, out, -1}, event, message);
}

static bool dfs(const dl_matrix_t *m, const graph_t *graph, dl_graph_t *out, stack_t *stack,
                dl_observer_t observer, void *context) {
    int color[DL_VERTICES] = {0};
    const graph_edge_t *next[DL_VERTICES] = {0};
    for (int root = 0; root < m->processes + m->resources; root++) {
        if (color[root] != 0) continue;
        color[root] = 1;
        next[root] = graph_neighbors(graph, (size_t)root);
        if (!stack_push(stack, root) || !graph_emit(observer, context, m, out, stack, root,
                         TRACE_DFS_PUSH, "Started DFS at an unvisited vertex.")) return false;
        int current;
        while (stack_peek(stack, &current)) {
            const graph_edge_t *link = next[current];
            if (link == NULL) {
                color[current] = 2;
                (void)stack_pop(stack, NULL);
                if (!graph_emit(observer, context, m, out, stack, current, TRACE_DFS_POP,
                                "Finished exploring the vertex.")) return false;
                continue;
            }
            next[current] = link->next;
            int neighbor = (int)link->destination;
            if (!graph_emit(observer, context, m, out, stack, neighbor, TRACE_DFS_VISIT,
                            "Followed an allocation or request edge.")) return false;
            if (color[neighbor] == 1) {
                int i = 0;
                while (stack->items[i] != neighbor) i++;
                for (; i < (int)stack->size; i++) out->cycle[out->cycle_count++] = stack->items[i];
                out->cycle[out->cycle_count++] = neighbor;
                return graph_emit(observer, context, m, out, stack, neighbor, TRACE_CYCLE_FOUND,
                                  "An edge returns to an active vertex and closes a cycle.");
            }
            if (color[neighbor] == 0) {
                color[neighbor] = 1;
                next[neighbor] = graph_neighbors(graph, (size_t)neighbor);
                if (!stack_push(stack, neighbor) || !graph_emit(observer, context, m, out, stack, neighbor,
                                 TRACE_DFS_PUSH, "Pushed the new vertex onto the DFS stack.")) return false;
            }
        }
    }
    return true;
}

bool deadlock_graph(const dl_matrix_t *m, dl_graph_t *out, dl_observer_t observer, void *context) {
    *out = (dl_graph_t){.current = -1};
    graph_t graph = {0};
    stack_t stack = {0};
    bool ok = graph_init(&graph, (size_t)(m->processes + m->resources)) &&
              stack_init(&stack, (size_t)(m->processes + m->resources)) &&
              build_graph(m, &graph, out) &&
              graph_emit(observer, context, m, out, &stack, -1, TRACE_STATE_CHANGE,
                         "Built the resource allocation graph.") &&
              dfs(m, &graph, out, &stack, observer, context);
    stack_destroy(&stack);
    graph_destroy(&graph);
    return ok;
}

static bool can_finish(const dl_matrix_t *m, const dl_check_t *check, int pid) {
    for (int r = 0; r < m->resources; r++) {
        if (m->demand[pid][r] > check->work[r]) return false;
    }
    return true;
}

bool deadlock_check(const dl_matrix_t *m, bool banker, dl_check_t *out,
                    dl_observer_t observer, void *context) {
    *out = (dl_check_t){0};
    cqueue_t queue = {0};
    if (!cqueue_init(&queue, (size_t)m->processes)) return false;
    for (int r = 0; r < m->resources; r++) out->work[r] = m->available[r];
    for (int p = 0; p < m->processes; p++) {
        bool holds_units = false;
        for (int r = 0; r < m->resources; r++) holds_units |= m->allocation[p][r] > 0;
        out->finish[p] = !banker && !holds_units;
        if (!out->finish[p]) (void)cqueue_enqueue(&queue, p);
    }
    bool ok = emit(observer, context, (dl_view_t){m, out, NULL, -1}, TRACE_STATE_CHANGE,
                   "Initialized Work from the available resources.");
    size_t attempts = 0;
    while (ok && queue.size > 0 && attempts < queue.size) {
        int pid = 0;
        (void)cqueue_dequeue(&queue, &pid);
        if (!can_finish(m, out, pid)) {
            (void)cqueue_enqueue(&queue, pid);
            attempts++;
            continue;
        }
        for (int r = 0; r < m->resources; r++) out->work[r] += m->allocation[pid][r];
        out->finish[pid] = true;
        out->sequence[out->count++] = pid;
        attempts = 0;
        ok = emit(observer, context, (dl_view_t){m, out, NULL, pid}, TRACE_WORK_UPDATE,
                  "The process can finish and release its allocated resources into Work.");
    }
    out->safe = queue.size == 0;
    cqueue_destroy(&queue);
    return ok && emit(observer, context, (dl_view_t){m, out, NULL, -1},
                      out->safe ? TRACE_SAFE_SEQUENCE : TRACE_REQUEST_DENIED,
                      out->safe ? "The finish simulation found no unfinished processes." :
                                  "A full pass made no progress. Some processes cannot finish.");
}

static void claim_units(dl_matrix_t *m, int pid, const int *units, int direction) {
    for (int r = 0; r < m->resources; r++) {
        int delta = units[r] * direction;
        m->available[r] -= delta;
        m->allocation[pid][r] += delta;
        m->demand[pid][r] -= delta;
    }
}

bool banker_claim(dl_matrix_t *m, int pid, const int *units, dl_check_t *out, const char **reason,
                  dl_observer_t observer, void *context) {
    *reason = NULL;
    for (int r = 0; r < m->resources; r++) {
        if (units[r] > m->demand[pid][r]) *reason = "Request exceeds remaining Need.";
    }
    if (*reason == NULL) {
        for (int r = 0; r < m->resources; r++) {
            if (units[r] > m->available[r]) *reason = "Request exceeds Available.";
        }
    }
    if (*reason == NULL) {
        claim_units(m, pid, units, 1);
        if (!deadlock_check(m, true, out, observer, context)) return false;
        if (!out->safe) {
            claim_units(m, pid, units, -1);
            *reason = "Request would leave the system unsafe. Rolled it back.";
        }
    }
    if (*reason != NULL && !deadlock_check(m, true, out, NULL, NULL)) return false;
    return emit(observer, context, (dl_view_t){m, out, NULL, pid},
                *reason == NULL ? TRACE_REQUEST_GRANTED : TRACE_REQUEST_DENIED,
                *reason == NULL ? "Granted the request after a successful safety check." : *reason);
}

bool deadlock_recover(dl_matrix_t *m, const dl_check_t *before, dl_strategy_t strategy,
                      int pid, int resource, int amount, const char **reason,
                      dl_observer_t observer, void *context) {
    *reason = NULL;
    if (pid < 0) {
        for (int p = 0; p < m->processes; p++) {
            if (!before->finish[p]) {
                pid = p;
                break;
            }
        }
    }
    if (pid < 0 || before->finish[pid]) {
        *reason = "Select a process marked deadlocked by matrix detection.";
    } else if (strategy == DL_PREEMPT && amount > m->allocation[pid][resource]) {
        *reason = "The victim holds fewer units than the preemption amount.";
    }
    if (*reason != NULL) {
        return emit(observer, context, (dl_view_t){m, before, NULL, pid}, TRACE_REQUEST_DENIED, *reason);
    }
    if (strategy == DL_PREEMPT) {
        m->allocation[pid][resource] -= amount;
        m->available[resource] += amount;
        return emit(observer, context, (dl_view_t){m, NULL, NULL, pid}, TRACE_RECOVERY_PREEMPT,
                    "Returned the preempted units to Available.");
    }
    for (int p = 0; p < m->processes; p++) {
        if (strategy == DL_TERMINATE_ALL ? before->finish[p] : p != pid) continue;
        for (int r = 0; r < m->resources; r++) {
            m->available[r] += m->allocation[p][r];
            m->allocation[p][r] = 0;
            m->demand[p][r] = 0;
        }
        if (!emit(observer, context, (dl_view_t){m, NULL, NULL, p}, TRACE_RECOVERY_TERMINATE,
                  "Terminated the victim and released its allocated resources.")) return false;
    }
    return true;
}
