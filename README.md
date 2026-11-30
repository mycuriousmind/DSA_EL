# OSim

OSim is an interactive, simulation-only operating-system process and resource
management teaching tool. The C11 engine computes all algorithms and emits complete
step snapshots; FastAPI transports JSON; React replays the trace.

## Current phase

The design/build skeleton and reusable C data-structure library are under active
construction. See `docs/DESIGN.md` for stable contracts.

## Build

```sh
make -C engine
make -C engine test
./scripts/test_all.sh
```

Host processes, memory, and kernel resources are never accessed. Disk/file-system
simulation, multicore scheduling, and real kernel integration are future scope.
