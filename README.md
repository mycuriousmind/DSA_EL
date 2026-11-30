# OSim

OSim is an interactive, simulation-only operating-system process and resource
management teaching tool. The C11 engine computes all algorithms and emits complete
step snapshots; FastAPI transports JSON; React replays the trace.

## Current phase

Phases 1 and 2 provide the stable design/build skeleton and the tested reusable C
data-structure library. See `docs/DESIGN.md` for contracts and `docs/TESTING.md` for
verification details.

## Build

```sh
make -C engine
make -C engine test
./scripts/test_all.sh
```

Host processes, memory, and kernel resources are never accessed. Disk/file-system simulation, multicore scheduling, and real kernel integration are future scope.
