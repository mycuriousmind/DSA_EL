#ifndef OSIM_PCB_H
#define OSIM_PCB_H

#include <stdbool.h>

enum { SIM_MAX_BURSTS = 31 };
typedef enum { PCB_NEW, PCB_READY, PCB_RUNNING, PCB_WAITING, PCB_TERMINATED } pcb_state_t;

typedef struct {
    int pid, arrival, priority, class_id, count;
    int bursts[SIM_MAX_BURSTS];
} process_input_t;

typedef struct pcb {
    process_input_t input;
    pcb_state_t state;
    int burst, remaining, level, slice, wake, waiting_since, ready_since;
    int cpu, io, waiting, response, end;
    bool killed;
    struct pcb *next;
} pcb_t;

const char *pcb_state_name(pcb_state_t state);
bool pcb_transition(pcb_t *pcb, pcb_state_t to);

#endif
