#include "pcb.h"

const char *pcb_state_name(pcb_state_t state) {
    static const char *const names[] = {"NEW", "READY", "RUNNING", "WAITING", "TERMINATED"};
    return (unsigned)state <= PCB_TERMINATED ? names[state] : "";
}

bool pcb_transition(pcb_t *pcb, pcb_state_t to) {
    bool allowed = false;
    switch (pcb->state) {
    case PCB_NEW: allowed = to == PCB_READY; break;
    case PCB_READY: allowed = to == PCB_RUNNING || to == PCB_TERMINATED; break;
    case PCB_RUNNING: allowed = to == PCB_READY || to == PCB_WAITING || to == PCB_TERMINATED; break;
    case PCB_WAITING: allowed = to == PCB_READY || to == PCB_TERMINATED; break;
    case PCB_TERMINATED: break;
    }
    if (allowed) {
        pcb->state = to;
    }
    return allowed;
}
