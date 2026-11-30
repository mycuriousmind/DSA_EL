#ifndef OSIM_SIM_CORE_H
#define OSIM_SIM_CORE_H

#include "pcb.h"
#include "ds/cqueue.h"
#include "ds/heap.h"
#include "ds/queue.h"
#include "io/trace.h"

enum { SIM_MAX_PROCESSES = 64, SIM_MAX_EVENTS = 128, SIM_MAX_LEVELS = 8,
       SIM_MAX_TIME = 10000 };

typedef enum { SIM_FCFS, SIM_SJF, SIM_SRTF, SIM_RR, SIM_PRIORITY, SIM_MLQ, SIM_MLFQ } sim_algorithm_t;
typedef enum { SIM_CREATE, SIM_TERMINATE, SIM_SET_PRIORITY } sim_action_t;
typedef enum { SIM_PROCESS, SIM_CS, SIM_IDLE } sim_segment_kind_t;
typedef enum { SIM_OK, SIM_LIMIT, SIM_OOM, SIM_INTERNAL } sim_status_t;

typedef struct {
    sim_algorithm_t algorithm;
    int quantum;
} sim_policy_t;

typedef struct {
    int t, pid, priority;
    sim_action_t action;
    process_input_t process;
} sim_event_t;

typedef struct {
    sim_algorithm_t algorithm;
    bool preemptive, lower_is_higher;
    int cost, levels, boost, process_count, event_count;
    sim_policy_t policies[SIM_MAX_LEVELS];
    process_input_t processes[SIM_MAX_PROCESSES];
    sim_event_t events[SIM_MAX_EVENTS];
} sim_request_t;

typedef struct {
    sim_policy_t policy;
    queue_t fifo;
    cqueue_t ring;
    heap_t heap;
} sim_ready_t;

typedef struct {
    sim_segment_kind_t kind;
    int pid, start, end;
} sim_segment_t;

typedef struct {
    pcb_t processes[SIM_MAX_PROCESSES];
    pcb_t *head, *tail, *running;
    sim_ready_t ready[SIM_MAX_LEVELS];
    queue_t waiting, terminated;
    sim_segment_t gantt[SIM_MAX_TIME];
    int count, levels, segments, t, busy, idle, switch_time, switches, preemptions;
} sim_state_t;

typedef bool (*sim_observer_t)(const sim_state_t *, trace_event_t, int pid,
                               const char *description, void *);

const char *sim_algorithm_name(sim_algorithm_t algorithm);
bool sim_uses_heap(sim_algorithm_t algorithm);
/* Request bounds, process definitions, and policy combinations are validated at the I/O boundary. */
sim_status_t sim_run(const sim_request_t *request, sim_state_t *state,
                     sim_observer_t observer, void *context);

#endif
