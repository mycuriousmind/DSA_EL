# OSim Design

## 1. Scope and invariants

OSim is a deterministic, single-core operating-system simulator. It never reads or
controls host processes, host memory, or kernel resources. The C11 engine is the
only layer that implements data structures, simulations, metrics, and trace state.
The API validates and transports requests. The web application formats inputs and
replays returned snapshots without recomputing algorithms.

The engine is stateless: one JSON document is read from standard input and one JSON
document is written to standard output. A fixed input must produce the same semantic
result and ordered trace (excluding explicitly reported wall-clock measurements).

## 2. Repository layout

```text
osim/
  engine/
    src/ds/        reusable data structures
    src/os/        PCB, simulator, scheduling, memory, deadlock, showdown
    src/io/        JSON boundary, output writer, trace storage
    src/main.c      stateless CLI dispatcher
    tests/          unit tests, fixtures, minimal test harness
    Makefile
  api/              FastAPI wrapper and pytest suite
  web/              Vite/React/TypeScript application
  docs/             design, decisions, mapping, complexity, testing
  scripts/          build/test/development entry points
  README.md
```

Generated files are confined to `engine/build`, Python caches, and web build/cache
directories.

## 3. C module contracts

All public functions are declared in a matching header. Structures have an owning
module; `destroy` releases owned storage, while borrowed values are never freed.
Fallible functions return `bool`, a documented integer error, or a typed status.
Every allocation is checked. There is no mutable global state.

### Data structures (`engine/src/ds`)

All structures use `int` payloads or integer IDs so ownership is unambiguous. Each
instance contains `ds_metrics_t { comparisons, swaps, pointer_moves, node_visits }`.

| Module | Principal interface | Invariants |
|---|---|---|
| `list` | init/destroy, push_front/back, remove_first, find | singly linked, head/tail/size agree |
| `queue` | init/destroy, enqueue/dequeue/peek | linked FIFO, O(1) ends |
| `cqueue` | init/destroy, enqueue/dequeue/peek | array ring, bounded capacity |
| `stack` | init/destroy, push/pop/peek | growable array, LIFO |
| `heap` | init/destroy, push/pop/peek | binary min-heap with comparator and stable tie key |
| `hashtable` | init/destroy, put/get/remove | separate chaining, rehash above 0.75 load |
| `dlist` | init/destroy, push_front, move_front, remove | doubly linked list with O(1) node updates |
| `bintree` | create/destroy, split, visit | owning binary nodes for buddy hierarchy |
| `graph` | init/destroy, add/remove edge, neighbors | directed adjacency lists, integer vertices |

### OS modules (`engine/src/os`)

`pcb` owns the PCB definition, validated state transitions, and PCB list. `sim_core`
owns the simulated clock, ready/waiting/running/terminated collections, event-script
application, context-switch accounting, and common metrics. Scheduler modules choose
the next PCB through a policy interface and never duplicate the simulation loop.
Memory modules own their simulated address spaces. Deadlock modules own graph/matrix
copies. `showdown` constructs identical deterministic workloads for each contender.

### I/O modules (`engine/src/io`)

`json_in` converts boundary JSON into validated request structures. A vendored
single-file parser may be used only here. `json_out` escapes strings and serializes
responses. `trace` owns an append-only growable array of steps and complete state
snapshots. No OS algorithm writes JSON directly.

## 4. Request schema

Common envelope (unknown fields are ignored; missing required fields are errors):

```json
{
  "module": "scheduling|process|memory|deadlock|showdown",
  "action": "module-specific-action",
  "config": {},
  "input": {}
}
```

Common definitions:

```json
{
  "process": {
    "pid": 1,
    "arrival": 0,
    "priority": 2,
    "class": 0,
    "bursts": [5, 3, 2]
  },
  "script_event": {
    "t": 12,
    "action": "CREATE|TERMINATE|SET_PRIORITY",
    "pid": 1,
    "process": null,
    "priority": 3
  }
}
```

`bursts` is an odd-length, non-negative CPU/IO alternating sequence. Scheduling and
process actions accept `input.processes` and optional `input.events`; scheduling
config contains `algorithm`, `quantum`, `preemptive`, `context_switch_cost`, and
optional MLQ/MLFQ queue definitions.

Memory actions use one of these payloads:

```json
{"total": 1024, "policy": "FIRST|BEST|WORST", "requests": [{"op":"ALLOC","pid":1,"size":64}]}
{"total": 1024, "min_block": 1, "requests": [{"op":"ALLOC","pid":1,"size":70}]}
{"algorithm":"FIFO|LRU|OPTIMAL", "frames":3, "references":[7,0,1,2]}
```

Deadlock actions use RAG vertices/edges, detection matrices
(`available`, `allocation`, `request`), or Banker matrices (`available`, `max`,
`allocation`) plus an optional resource request `{pid, resources}`. Matrix rows are
processes and columns are resource types; all entries are non-negative integers.

Showdown uses `{ "kind": "QUEUE|PRIORITY|LRU", "n": 1000, "seed": 1 }`.

## 5. Response schema

Success always has all fields:

```json
{
  "ok": true,
  "result": {},
  "metrics": {},
  "steps": [],
  "error": null
}
```

Failure is:

```json
{
  "ok": false,
  "result": null,
  "metrics": null,
  "steps": [],
  "error": {"code":"INVALID_INPUT", "message":"action is required"}
}
```

Error codes are `INVALID_JSON`, `INVALID_INPUT`, `UNKNOWN_MODULE`,
`UNKNOWN_ACTION`, `OUT_OF_MEMORY`, and `INTERNAL_ERROR`. Algorithm-specific denial
(allocation failure, unsafe Banker request, illegal state transition) is a successful
simulation result with a documented reason unless the request itself is malformed.

## 6. Trace format

```json
{
  "t": 4,
  "event": "DISPATCH",
  "description": "P2 entered the CPU",
  "state": {"running":2,"ready":[3,1],"waiting":[]}
}
```

`t` is simulated time where time exists and otherwise a zero-based atomic step
index. `state` is a full post-event snapshot sufficient to draw and navigate the
relevant view. Event ordering at the same time is: completions, scripted termination
or modification, arrivals/creation, preemption decision, dispatch, execution.

Canonical event enum:

```text
PROCESS_CREATE PROCESS_ARRIVE STATE_CHANGE DISPATCH PREEMPT CPU_TICK
IO_REQUEST IO_COMPLETE TERMINATE PRIORITY_CHANGE CONTEXT_SWITCH IDLE
QUEUE_ENQUEUE QUEUE_DEQUEUE HEAP_INSERT HEAP_SWAP HEAP_EXTRACT
ALLOC ALLOC_FAIL FREE SPLIT MERGE PAGE_HIT PAGE_FAULT PAGE_EVICT
EDGE_ADD EDGE_REMOVE DFS_PUSH DFS_VISIT DFS_POP CYCLE_FOUND
WORK_UPDATE PROCESS_FINISH SAFE_SEQUENCE REQUEST_GRANTED REQUEST_DENIED
RECOVERY_TERMINATE RECOVERY_PREEMPT SHOWDOWN_OPERATION
```

Scheduler results include `gantt: [{"pid":1,"kind":"PROCESS","start":0,"end":3}]`;
`kind` is `PROCESS`, `CS`, or `IDLE` and non-process segments omit `pid`.

## 7. Determinism and scheduling rules

Lower arrival time wins ties, then lower PID. Priority uses lower numeric value as
higher priority. Simultaneous I/O completion is ordered by PID. A zero CPU burst is
completed without consuming a tick. Context-switch time is charged only when the CPU
changes from one process to another and is represented in the Gantt output.

Metrics use simulated time. Waiting is time in Ready, turnaround is termination minus
arrival, response is first dispatch minus arrival, throughput is completed processes
per makespan, and utilization is CPU process time divided by makespan.

## 8. Build and verification

The default engine build uses `-std=c11 -Wall -Wextra -Werror`. `make test` runs all
C tests. `make sanitize` rebuilds and runs them with AddressSanitizer and
UndefinedBehaviorSanitizer. `scripts/test_all.sh` builds and tests each implemented
layer and skips only layers whose dependency manifest has not yet been introduced.

Before a contract changes, this document changes first. Ambiguous choices are logged
in `DECISIONS.md`.
