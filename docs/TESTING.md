# Testing

`make -C engine test` compiles with C11, all warnings enabled as errors, and runs the
minimal in-repo harness. `make -C engine sanitize` runs the same suite under ASan and
UBSan where supported. `scripts/test_all.sh` is the repository-wide CI entry point.

Hand-worked algorithm fixtures are added with their owning implementation phase so
expected results are committed alongside the code that consumes them.

## Phase 2 verification

The reusable structure suite contains 200 assertions covering empty behavior,
FIFO/LIFO order, circular wraparound, dynamic growth, deterministic heap ordering,
hash-table rehash/update/removal (including negative keys), doubly linked node moves,
binary-tree split/merge, graph duplicate suppression, and invalid vertex bounds.

On Windows, the installed MinGW distribution does not include `libasan` or
`libubsan`. The same sources and tests were therefore compiled and run with Ubuntu
24.04 WSL GCC using `-fsanitize=address,undefined`; all 200 assertions passed with no
sanitizer report. On Linux, `make sanitize` performs this build directly.

## Phase 3 scheduling and process fixtures

`make -C engine test` runs the C harness and the standard-library Python CLI fixture
runner. The P1–P5 example uses arrivals 0, 1, 2, 3, 4 and bursts 5, 3, 1, 2, 4.
In [the fixtures](../engine/tests/fixtures/scheduling.json), each CPU pair gives
the PID and duration in dispatch order. Since there is no I/O or switch overhead
in this example, each wait is finish time minus arrival and CPU burst.

| Policy | Finish times in PID order | Average wait |
|---|---|---:|
| FCFS | 5, 8, 9, 11, 15 | 4.6 |
| SJF | 5, 11, 6, 8, 15 | 4.0 |
| SRTF | 11, 5, 3, 7, 15 | 3.2 |
| RR, quantum 2 | 13, 12, 5, 9, 15 | 5.8 |
| RR, quantum 20 | 5, 8, 9, 11, 15 | 4.6 |
| Nonpreemptive Priority | 5, 8, 9, 11, 15 | 4.6 |
| Preemptive Priority | 11, 4, 5, 7, 15 | 3.4 |
| MLQ, RR then FCFS | 13, 5, 4, 15, 9 | 4.2 |
| MLFQ, quanta 2 and 4 | 12, 13, 5, 7, 15 | 5.4 |

For the I/O fixture, P1 runs from 0 to 1 and blocks until 3. Switching costs one
tick, so P2 runs from 2 to 4 and P1 resumes at 5. Both wait two ticks. In the
dynamic SRTF fixture, P2 arrives at 1 and is killed at 2 after running one tick.
P1 waits exactly one tick and completes at 9. In the feedback fixture, each
process uses a one-tick top-level slice, then P1 runs at the lower level until
the boost at 3 puts P2 ahead of it.

The runner checks every snapshot against PCB states, trace determinism, script
replay prefix stability, malformed input, illegal state transitions, makespan
accounting, and turnaround decomposition. The native strict build and Ubuntu
24.04 WSL GCC builds with ASan and UBSan run the same checks.
