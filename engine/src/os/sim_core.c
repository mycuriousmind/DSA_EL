#include "sim_core.h"

#include <string.h>

typedef struct {
    const sim_request_t *request;
    sim_state_t *state;
    sim_observer_t observe;
    void *context;
    sim_status_t status;
    int last_pid, switch_left;
    bool switched;
} simulation_t;

const char *sim_algorithm_name(sim_algorithm_t algorithm) {
    static const char *const names[] = {"FCFS", "SJF", "SRTF", "RR", "PRIORITY", "MLQ", "MLFQ"};
    return (unsigned)algorithm <= SIM_MLFQ ? names[algorithm] : "";
}

bool sim_uses_heap(sim_algorithm_t algorithm) {
    return algorithm == SIM_SJF || algorithm == SIM_SRTF || algorithm == SIM_PRIORITY;
}

static void emit(simulation_t *sim, trace_event_t event, int pid, const char *description) {
    if (sim->status == SIM_OK && sim->observe != NULL &&
        !sim->observe(sim->state, event, pid, description, sim->context)) {
        sim->status = SIM_OOM;
    }
}

static bool check(simulation_t *sim, bool success, sim_status_t failure) {
    if (!success && sim->status == SIM_OK) {
        sim->status = failure;
    }
    return success;
}

static bool earlier(const pcb_t *left, const pcb_t *right) {
    return left->input.arrival < right->input.arrival ||
           (left->input.arrival == right->input.arrival && left->input.pid < right->input.pid);
}

static pcb_t *find_pid(sim_state_t *s, int pid) {
    for (pcb_t *p = s->head; p != NULL; p = p->next) {
        if (p->input.pid == pid) {
            return p;
        }
    }
    return NULL;
}

static pcb_t *add_process(sim_state_t *s, const process_input_t *input) {
    pcb_t *p = &s->processes[s->count++];
    pcb_t **position = &s->head;
    p->input = *input;
    p->remaining = input->bursts[0];
    p->response = -1;
    p->end = -1;
    while (*position != NULL && earlier(*position, p)) {
        position = &(*position)->next;
    }
    p->next = *position;
    *position = p;
    if (p->next == NULL) {
        s->tail = p;
    }
    return p;
}

static int rank(const simulation_t *sim, const pcb_t *p, sim_algorithm_t algorithm) {
    if (algorithm != SIM_PRIORITY) {
        return p->remaining;
    }
    return sim->request->lower_is_higher ? p->input.priority : -p->input.priority;
}

static bool insert(simulation_t *sim, pcb_t *p) {
    sim_ready_t *q = &sim->state->ready[p->level];
    sim_algorithm_t algorithm = q->policy.algorithm;
    int pid = p->input.pid;
    if (sim_uses_heap(algorithm)) {
        return check(sim, heap_push(&q->heap,
                     (heap_item_t){pid, rank(sim, p, algorithm), p->input.arrival}), SIM_OOM);
    }
    if (algorithm == SIM_RR) {
        return check(sim, cqueue_enqueue(&q->ring, pid), SIM_INTERNAL);
    }
    return check(sim, queue_enqueue(&q->fifo, pid), SIM_OOM);
}

static bool next_pid(sim_ready_t *q, bool pop, int *pid) {
    if (sim_uses_heap(q->policy.algorithm)) {
        heap_item_t item;
        if (!(pop ? heap_pop(&q->heap, &item) : heap_peek(&q->heap, &item))) {
            return false;
        }
        *pid = item.value;
        return true;
    }
    if (q->policy.algorithm == SIM_RR) {
        return pop ? cqueue_dequeue(&q->ring, pid) : cqueue_peek(&q->ring, pid);
    }
    return pop ? queue_dequeue(&q->fifo, pid) : queue_peek(&q->fifo, pid);
}

static pcb_t *pick(sim_state_t *s) {
    int pid;
    for (int level = 0; level < s->levels; level++) {
        if (next_pid(&s->ready[level], false, &pid)) {
            return find_pid(s, pid);
        }
    }
    return NULL;
}

static bool remove_ready(simulation_t *sim, pcb_t *p) {
    sim_ready_t *q = &sim->state->ready[p->level];
    int pid = p->input.pid;
    if (sim_uses_heap(q->policy.algorithm)) {
        heap_item_t saved[SIM_MAX_PROCESSES];
        size_t count = 0;
        bool found = false;
        for (size_t i = 0; i < q->heap.size; i++) {
            heap_item_t item = q->heap.items[i];
            if (item.value == pid) {
                found = true;
            } else {
                saved[count++] = item;
            }
        }
        q->heap.size = 0;
        for (size_t i = 0; i < count; i++) {
            if (!check(sim, heap_push(&q->heap, saved[i]), SIM_OOM)) {
                return false;
            }
        }
        return check(sim, found, SIM_INTERNAL);
    }
    if (q->policy.algorithm == SIM_RR) {
        size_t count = q->ring.size;
        bool found = false;
        for (size_t i = 0; i < count; i++) {
            int entry;
            if (!check(sim, cqueue_dequeue(&q->ring, &entry), SIM_INTERNAL)) {
                return false;
            }
            if (entry == pid) {
                found = true;
            } else if (!check(sim, cqueue_enqueue(&q->ring, entry), SIM_INTERNAL)) {
                return false;
            }
        }
        return check(sim, found, SIM_INTERNAL);
    }
    return check(sim, queue_remove_first(&q->fifo, pid), SIM_INTERNAL);
}

static void ready(simulation_t *sim, pcb_t *p, trace_event_t event, const char *description) {
    if (!check(sim, pcb_transition(p, PCB_READY), SIM_INTERNAL) || !insert(sim, p)) {
        return;
    }
    p->ready_since = sim->state->t;
    emit(sim, event, p->input.pid, description);
    bool heap = sim_uses_heap(sim->state->ready[p->level].policy.algorithm);
    emit(sim, heap ? TRACE_HEAP_INSERT : TRACE_QUEUE_ENQUEUE, p->input.pid,
         heap ? "Added the process to the ready heap." : "Added the process to the ready queue.");
}

static void finish(simulation_t *sim, pcb_t *p, bool killed) {
    sim_state_t *s = sim->state;
    int pid = p->input.pid;
    if (p->state == PCB_READY) {
        if (!remove_ready(sim, p)) {
            return;
        }
        p->waiting += s->t - p->ready_since;
    } else if (p->state == PCB_WAITING) {
        if (!check(sim, queue_remove_first(&s->waiting, pid), SIM_INTERNAL)) {
            return;
        }
        p->io += s->t - p->waiting_since;
    } else {
        s->running = NULL;
    }
    if (!check(sim, pcb_transition(p, PCB_TERMINATED), SIM_INTERNAL) ||
        !check(sim, queue_enqueue(&s->terminated, pid), SIM_OOM)) {
        return;
    }
    p->end = s->t;
    p->killed = killed;
    emit(sim, TRACE_TERMINATE, pid, killed ? "Script terminated the process." : "Process finished its last CPU burst.");
}

static bool quantum_used(const sim_state_t *s, const pcb_t *p) {
    const sim_policy_t *policy = &s->ready[p->level].policy;
    return policy->algorithm == SIM_RR && p->slice >= policy->quantum;
}

static bool exhaust_quantum(simulation_t *sim, pcb_t *p) {
    p->slice = 0;
    if (sim->request->algorithm == SIM_MLFQ && p->level + 1 < sim->state->levels) {
        p->level++;
        return true;
    }
    return false;
}

static void complete_cpu(simulation_t *sim) {
    sim_state_t *s = sim->state;
    pcb_t *p = s->running;
    if (p->burst + 1 == p->input.count) {
        finish(sim, p, false);
        return;
    }
    bool demoted = quantum_used(s, p) && exhaust_quantum(sim, p);
    if (sim->request->algorithm != SIM_MLFQ) {
        p->slice = 0;
    }
    p->wake = s->t + p->input.bursts[p->burst + 1];
    p->waiting_since = s->t;
    p->burst++;
    p->remaining = p->input.bursts[p->burst];
    s->running = NULL;
    if (!check(sim, pcb_transition(p, PCB_WAITING), SIM_INTERNAL) ||
        !check(sim, queue_enqueue(&s->waiting, p->input.pid), SIM_OOM)) {
        return;
    }
    emit(sim, TRACE_IO_REQUEST, p->input.pid, "Process started an I/O burst.");
    if (demoted) {
        emit(sim, TRACE_QUEUE_DEMOTE, p->input.pid, "Process used its quantum and moved down a level.");
    }
}

static void complete_io(simulation_t *sim) {
    sim_state_t *s = sim->state;
    for (pcb_t *p = s->head; p != NULL && sim->status == SIM_OK; p = p->next) {
        if (p->state != PCB_WAITING || p->wake != s->t) {
            continue;
        }
        if (!check(sim, queue_remove_first(&s->waiting, p->input.pid), SIM_INTERNAL)) {
            return;
        }
        p->io += s->t - p->waiting_since;
        p->burst++;
        p->remaining = p->input.bursts[p->burst];
        ready(sim, p, TRACE_IO_COMPLETE, "Process finished I/O and is ready again.");
    }
}

static void script(simulation_t *sim, bool creates) {
    sim_state_t *s = sim->state;
    for (int i = 0; i < sim->request->event_count && sim->status == SIM_OK; i++) {
        const sim_event_t *event = &sim->request->events[i];
        if (event->t != s->t || (event->action == SIM_CREATE) != creates) {
            continue;
        }
        pcb_t *p = find_pid(s, event->pid);
        if (creates) {
            if (p != NULL) {
                emit(sim, TRACE_REQUEST_DENIED, event->pid, "PID is already reserved.");
            } else {
                p = add_process(s, &event->process);
                p->level = sim->request->algorithm == SIM_MLQ ? p->input.class_id : 0;
                emit(sim, TRACE_PROCESS_CREATE, event->pid, "Script created a new process.");
                ready(sim, p, TRACE_PROCESS_ARRIVE, "Created process entered the ready state.");
            }
        } else if (p == NULL || p->state == PCB_NEW || p->state == PCB_TERMINATED) {
            emit(sim, TRACE_REQUEST_DENIED, event->pid, "The target process is not active.");
        } else if (event->action == SIM_TERMINATE) {
            finish(sim, p, true);
        } else {
            bool rekey = p->state == PCB_READY && s->ready[p->level].policy.algorithm == SIM_PRIORITY;
            if (rekey && !remove_ready(sim, p)) {
                return;
            }
            p->input.priority = event->priority;
            if (!rekey || insert(sim, p)) {
                emit(sim, TRACE_PRIORITY_CHANGE, event->pid, "Script changed the process priority.");
            }
        }
    }
}

static void boost(simulation_t *sim) {
    sim_state_t *s = sim->state;
    int interval = sim->request->boost;
    if (sim->request->algorithm != SIM_MLFQ || interval == 0 ||
        s->t == 0 || s->t % interval != 0) {
        return;
    }
    int pids[SIM_MAX_PROCESSES];
    int count = 0;
    bool active = false;
    for (int level = 0; level < s->levels; level++) {
        int pid;
        while (next_pid(&s->ready[level], true, &pid)) {
            pids[count++] = pid;
        }
    }
    for (pcb_t *p = s->head; p != NULL; p = p->next) {
        if (p->state == PCB_READY || p->state == PCB_RUNNING || p->state == PCB_WAITING) {
            p->level = 0;
            p->slice = 0;
            active = true;
        }
    }
    for (int i = 0; i < count && sim->status == SIM_OK; i++) {
        (void)insert(sim, find_pid(s, pids[i]));
    }
    if (count > 0 && s->running != NULL && sim->status == SIM_OK) {
        pcb_t *p = s->running;
        s->running = NULL;
        s->preemptions++;
        ready(sim, p, TRACE_PREEMPT, "Periodic boost rotated the running process behind its peers.");
    }
    if (active) {
        emit(sim, TRACE_PRIORITY_BOOST, -1, "Periodic boost reset active processes to the top queue.");
    }
}

static bool outranks(simulation_t *sim, pcb_t *next, pcb_t *running) {
    if (next == NULL) {
        return false;
    }
    if (next->level != running->level) {
        return next->level < running->level;
    }
    sim_algorithm_t alg = sim->request->algorithm;
    if (alg != SIM_SRTF && !(alg == SIM_PRIORITY && sim->request->preemptive)) {
        return false;
    }
    int a = rank(sim, next, alg);
    int b = rank(sim, running, alg);
    return a < b || (a == b && earlier(next, running));
}

static void preempt(simulation_t *sim) {
    sim_state_t *s = sim->state;
    pcb_t *p = s->running;
    if (p == NULL) {
        return;
    }
    pcb_t *next = pick(s);
    bool expired = quantum_used(s, p);
    if (!expired && !outranks(sim, next, p)) {
        return;
    }
    bool demoted = expired && exhaust_quantum(sim, p);
    if (next == NULL && !demoted) {
        return;
    }
    s->running = NULL;
    s->preemptions++;
    ready(sim, p, TRACE_PREEMPT, expired ? "Process used its time quantum." : "A higher-ranked process became ready.");
    if (demoted) {
        emit(sim, TRACE_QUEUE_DEMOTE, p->input.pid, "Process moved down a queue level.");
    }
}

static void tick(simulation_t *sim, sim_segment_kind_t kind, int pid) {
    sim_state_t *s = sim->state;
    sim_segment_t *last = s->segments > 0 ? &s->gantt[s->segments - 1] : NULL;
    if (last != NULL && last->kind == kind && last->pid == pid) {
        last->end++;
    } else {
        s->gantt[s->segments++] = (sim_segment_t){kind, pid, s->t, s->t + 1};
    }
    s->t++;
}

static void dispatch(simulation_t *sim, pcb_t *p) {
    sim_state_t *s = sim->state;
    sim_ready_t *q = &s->ready[p->level];
    int pid;
    if (!check(sim, next_pid(q, true, &pid) && pid == p->input.pid, SIM_INTERNAL) ||
        !check(sim, pcb_transition(p, PCB_RUNNING), SIM_INTERNAL)) {
        return;
    }
    p->waiting += s->t - p->ready_since;
    if (p->response < 0) {
        p->response = s->t - p->input.arrival;
    }
    s->running = p;
    sim->switched = false;
    if (sim->last_pid >= 0 && sim->last_pid != pid && sim->request->cost == 0) {
        s->switches++;
    }
    sim->last_pid = pid;
    bool heap = sim_uses_heap(q->policy.algorithm);
    emit(sim, heap ? TRACE_HEAP_EXTRACT : TRACE_QUEUE_DEQUEUE, pid,
         heap ? "Extracted the next process from the ready heap." : "Removed the next process from the ready queue.");
    emit(sim, TRACE_DISPATCH, pid, "Process entered the CPU.");
}

static bool pending(const simulation_t *sim) {
    const sim_state_t *s = sim->state;
    if ((size_t)s->count != s->terminated.size) {
        return true;
    }
    for (int i = 0; i < sim->request->event_count; i++) {
        if (sim->request->events[i].t > s->t) {
            return true;
        }
    }
    return false;
}

static void run_clock(simulation_t *sim) {
    sim_state_t *s = sim->state;
    while (sim->status == SIM_OK) {
        if (s->running != NULL && s->running->remaining == 0) {
            complete_cpu(sim);
        }
        complete_io(sim);
        script(sim, false);
        for (pcb_t *p = s->head; p != NULL && sim->status == SIM_OK; p = p->next) {
            if (p->state == PCB_NEW && p->input.arrival == s->t) {
                ready(sim, p, TRACE_PROCESS_ARRIVE, "Process arrived and entered the ready state.");
            }
        }
        script(sim, true);
        boost(sim);
        preempt(sim);
        bool advance = false;
        while (sim->status == SIM_OK && !advance) {
            pcb_t *next = s->running == NULL ? pick(s) : NULL;
            if (next != NULL && sim->switch_left == 0) {
                if (!sim->switched && sim->last_pid >= 0 && sim->last_pid != next->input.pid &&
                    sim->request->cost > 0) {
                    sim->switch_left = sim->request->cost;
                    s->switches++;
                    sim->switched = true;
                } else {
                    dispatch(sim, next);
                }
            }
            if (s->running != NULL && s->running->remaining == 0) {
                complete_cpu(sim);
                complete_io(sim);
                preempt(sim);
                continue;
            }
            if (sim->status != SIM_OK || (!pending(sim) && sim->switch_left == 0)) {
                return;
            }
            if (!check(sim, s->t < SIM_MAX_TIME, SIM_LIMIT)) {
                return;
            }
            if (sim->switch_left > 0) {
                sim->switch_left--;
                s->switch_time++;
                tick(sim, SIM_CS, -1);
                emit(sim, TRACE_CONTEXT_SWITCH, -1, "CPU spent one tick on context-switch overhead.");
            } else if (s->running != NULL) {
                pcb_t *p = s->running;
                p->remaining--;
                p->slice++;
                p->cpu++;
                s->busy++;
                tick(sim, SIM_PROCESS, p->input.pid);
                emit(sim, TRACE_CPU_TICK, p->input.pid, "Running process used one CPU tick.");
            } else {
                s->idle++;
                sim->last_pid = -1;
                sim->switched = false;
                tick(sim, SIM_IDLE, -1);
                emit(sim, TRACE_IDLE, -1, "CPU was idle for one tick.");
            }
            advance = true;
        }
    }
}

sim_status_t sim_run(const sim_request_t *request, sim_state_t *s,
                     sim_observer_t observer, void *context) {
    memset(s, 0, sizeof(*s));
    simulation_t sim = {request, s, observer, context, SIM_OK, -1, 0, false};
    s->levels = request->levels;
    for (int i = 0; i < s->levels; i++) {
        sim_ready_t *q = &s->ready[i];
        q->policy = request->policies[i];
        if (sim_uses_heap(q->policy.algorithm)) {
            (void)check(&sim, heap_init(&q->heap, SIM_MAX_PROCESSES), SIM_OOM);
        } else if (q->policy.algorithm == SIM_RR) {
            (void)check(&sim, cqueue_init(&q->ring, SIM_MAX_PROCESSES), SIM_OOM);
        }
    }
    for (int i = 0; i < request->process_count; i++) {
        pcb_t *p = add_process(s, &request->processes[i]);
        p->level = request->algorithm == SIM_MLQ ? p->input.class_id : 0;
    }
    run_clock(&sim);
    for (int i = 0; i < s->levels; i++) {
        queue_destroy(&s->ready[i].fifo);
        cqueue_destroy(&s->ready[i].ring);
        heap_destroy(&s->ready[i].heap);
    }
    queue_destroy(&s->waiting);
    queue_destroy(&s->terminated);
    return sim.status;
}
