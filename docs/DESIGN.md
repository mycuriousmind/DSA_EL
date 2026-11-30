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
QUEUE_DEMOTE PRIORITY_BOOST
```

Scheduler results include `gantt: [{"pid":1,"kind":"PROCESS","start":0,"end":3}]`;
`kind` is `PROCESS`, `CS`, or `IDLE` and non-process segments omit `pid`.

## 7. Determinism and scheduling rules

Lower arrival time wins ties, then lower PID. Priority uses lower numeric value as
higher priority by default. Simultaneous I/O completion is ordered by arrival/PID. A zero CPU burst is
completed without consuming a tick. Context-switch time is charged only when the CPU
changes from one process to another and is represented in the Gantt output.

Metrics use simulated time. Waiting is time in Ready, turnaround is termination minus
arrival, response is first dispatch minus arrival, throughput is completed processes
per makespan, and utilization is CPU process time divided by makespan.

### Phase 3 scheduling and process endpoints

Both modules accept action `simulate`. The process module also accepts
`transition` with `input.from` and `input.to` (uppercase state names) and returns
`result.allowed`. The CLI is split into a JSON parser and writer, a scheduling
adapter, and a typed simulator (`sim_run`) with a synchronous snapshot callback.
Snapshots borrow simulator state for the duration of the callback. The adapter
buffers the response so an error never leaves a partial JSON document.

Algorithms are `FCFS`, `SJF`, `SRTF`, `RR`, `PRIORITY`, `MLQ`, and `MLFQ`.
Defaults are FCFS, quantum 2, nonpreemptive priority, lower-number-first priority,
and zero context switch cost. `lower_is_higher` reverses priority order when false.
SJF and SRTF rank the current CPU burst. MLQ uses `config.queues`, an array of
`{"algorithm":"FCFS|RR|SJF|PRIORITY","quantum":2}` in strict priority order.
The default is RR above FCFS. MLFQ uses `config.quanta` (default [2,4,8]) and
`config.boost_interval` (default 0, disabled). Higher levels interrupt lower levels.
An interrupted job rejoins its level behind waiting peers and retains the CPU time
used toward its quantum. MLFQ keeps its level and used quantum across I/O, demotes
on quantum exhaustion (including a burst ending at the quantum), and resets both
on a boost. A boost orders ready jobs by previous queue order, highest level first,
and puts the running job behind any ready jobs.
Within FIFO service, release/requeue chronology precedes arrival/PID. Simultaneous
initial arrivals and I/O completions are separately sorted by arrival/PID.

`CREATE` uses `event.process` and sets arrival to the event time. Equal-time script
actions are stable within two groups: terminate/priority actions run after I/O
completions and before arrivals, and creates run after initial arrivals. PID reuse,
missing live targets, and attempts to mutate a New process are traced denials.
At a quantum boundary, new ready entries precede the expired job's requeue.
An equal-key heap arrival does not interrupt a running process except when the
arrival/PID tie-break ranks it ahead. I/O completion for a zero I/O burst occurs at
the same simulated time. Idle gaps reset CPU ownership. During a context switch,
arrivals and scripts still run, and the next dispatch is selected at the end.

The result returns `algorithm`, `processes`, and `gantt`. Process records include
`pid`, `arrival`, `priority`, `class`, `bursts`, `burst_index`, `remaining`,
`level`, `state`, `cpu_time`, `io_time`, `waiting`, `turnaround`, `response`,
and `termination` (`COMPLETED`, `SCRIPT`, or null). Unobserved response and
turnaround are null. Global metrics report completed and terminated counts separately.
Averages for waiting and turnaround include all terminated processes and response
averages only include dispatched jobs. Utilization is a fraction in [0,1].
Snapshots include PCB records, running PID or null, ready/waiting/terminated PID
lists, and `queues` with the raw heap or ring layout and indices for playback.
Each step has an optional `pid` inside its state. Snapshots are copied into JSON
immediately. Limits are 64 total processes (including creates), 128 script events,
31 bursts per process, 8 queue levels, 10,000 simulated ticks, and a 1 MiB request.
An exceeded simulation horizon returns `INVALID_INPUT`.

### Local web interface

Vite serves the React app and proxies `/api` to FastAPI on loopback.
`POST /api/{module}/{action}` takes `config` and `input`, then forwards the
complete envelope to the native executable. The bridge applies a timeout and
preserves engine responses. The UI maintains a local replay cursor and uses
the engine's timestamps, snapshots, and results for both dashboards.
Memory, deadlock, and performance use the same bridge and replay model.

### Memory, deadlock, and performance endpoints

- `memory/contiguous` takes `input.total` and `input.requests` (ALLOC with pid
  and size, FREE with pid), plus `config.policy` (FIRST, BEST, WORST). Allocation
  assigns one block per PID. External fragmentation is total free space minus the
  largest free span. Exact-size contiguous allocation has zero internal fragmentation.
- `memory/buddy` uses the same input, with a power-of-two total up to 4096 and
  optional power-of-two `config.min_block`. The binary tree uses indexed children.
  Free lists hold node indices by order. Equal-size candidates use list order.
- `memory/paging` takes `input.frames`, `input.references`, and
  `config.algorithm` (FIFO, LRU, OPTIMAL). Empty frame slots are null, and
  OPTIMAL breaks victim ties by the lowest frame index. Contiguous and paging
  results include a same-workload comparison.
- `deadlock/detect` takes `available`, `allocation`, and `request` in input.
  Row and column IDs are zero-based. The graph is derived from nonzero matrix
  entries. Resource totals are available plus allocated units. The matrix
  result is authoritative. `deadlock/banker` substitutes `max` for the request
  matrix and accepts optional `claim: {pid, resources}`. `deadlock/recover`
  uses detection input plus `recovery: {strategy, pid?, resource?, amount?}`.
  Strategies are TERMINATE_ONE, TERMINATE_ALL, and PREEMPT. Unspecified
  termination chooses the lowest deadlocked row. Preemption models rollback of
  the victim to its pre-allocation state for the released units and preserves
  its outstanding request. Detection reruns on the resulting matrices.
- `showdown/showdown` takes `input.kind` (QUEUE, PRIORITY, LRU) and `input.n`
  (1–100000) plus an optional non-negative `seed` for Priority and LRU.
  Both implementations consume the same deterministic workload
  and report counters, a checksum, elapsed monotonic time, and complexity.
  Comparison points use the subset of 100, 1000, and 10000 below N, plus N.
- `scheduling/compare` takes the scheduling workload and common settings,
  and returns one engine metric row per algorithm. MLQ defaults to two queues,
  with classes mapped to those queues by class modulo 2 for this comparison.

Memory snapshots show blocks, buddy-tree paths, free orders, or paging frames
and recency. Deadlock snapshots show active graph vertices or work, finish,
and sequence vectors. CLI boundaries cap memory workloads at 128 allocation
operations or 1024 references, page frames at 64, and matrices at 16 by 16.

## 8. Build and verification

The default engine build uses `-std=c11 -Wall -Wextra -Werror`. `make test` runs all
C tests. `make sanitize` rebuilds and runs them with AddressSanitizer and
UndefinedBehaviorSanitizer. `scripts/test_all.sh` builds and tests each implemented
layer and skips only layers whose dependency manifest has not yet been introduced.

Before a contract changes, this document changes first. Ambiguous choices are logged
in `DECISIONS.md`.
