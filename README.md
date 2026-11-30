# OSim

OSim is an interactive, simulation-only operating-system process and resource
management teaching tool. The C11 engine computes all algorithms and emits complete
step snapshots; FastAPI transports JSON; React replays the trace.

## Current phase

Phase 3 adds the scheduling and process CLI. It simulates seven CPU scheduling
policies, I/O bursts, context-switch overhead, and timed process actions, with
JSON snapshots for replay. See `docs/DESIGN.md` for contracts and `docs/TESTING.md`
for the hand-worked fixtures.

## Build

The C build requires GCC or Clang and Make. The CLI fixtures also use Python 3.

```sh
make -C engine
make -C engine test
./scripts/test_all.sh
```

Host processes, memory, and kernel resources are never accessed. Disk/file-system simulation, multicore scheduling, and real kernel integration are future scope.
