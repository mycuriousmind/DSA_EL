#include "trace.h"

const char *trace_event_name(trace_event_t event) {
    static const char *const names[] = {
        "PROCESS_CREATE", "PROCESS_ARRIVE", "STATE_CHANGE", "DISPATCH",
        "PREEMPT", "CPU_TICK", "IO_REQUEST", "IO_COMPLETE", "TERMINATE",
        "PRIORITY_CHANGE", "CONTEXT_SWITCH", "IDLE", "QUEUE_ENQUEUE",
        "QUEUE_DEQUEUE", "HEAP_INSERT", "HEAP_SWAP", "HEAP_EXTRACT", "ALLOC",
        "ALLOC_FAIL", "FREE", "SPLIT", "MERGE", "PAGE_HIT", "PAGE_FAULT",
        "PAGE_EVICT", "EDGE_ADD", "EDGE_REMOVE", "DFS_PUSH", "DFS_VISIT",
        "DFS_POP", "CYCLE_FOUND", "WORK_UPDATE", "PROCESS_FINISH",
        "SAFE_SEQUENCE", "REQUEST_GRANTED", "REQUEST_DENIED",
        "RECOVERY_TERMINATE", "RECOVERY_PREEMPT", "SHOWDOWN_OPERATION",
        "QUEUE_DEMOTE", "PRIORITY_BOOST"
    };
    const unsigned int count = (unsigned int)(sizeof(names) / sizeof(names[0]));
    if ((unsigned int)event >= count) {
        return "UNKNOWN";
    }
    return names[event];
}
