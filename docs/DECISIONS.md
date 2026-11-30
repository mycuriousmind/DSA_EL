# Decisions

## D-001: Integer payloads in reusable structures

The OS workloads use integer process, page, resource, and node identifiers. Phase 2
data structures therefore store `int` values rather than unowned `void *` pointers.
This makes ownership and allocation-failure behavior explicit. Domain records stay in
their owning OS modules and structures hold stable IDs.

## D-002: Timestamps and same-time events

Trace timestamps are simulated time where applicable and step indexes otherwise.
At one time instant, completions precede scripted changes, arrivals, scheduling, and
execution. PID breaks all remaining ties.

## D-003: Buddy total size

Non-power-of-two total memory is rejected rather than silently truncated. Allocation
requests are rounded up to the next supported power-of-two block and the difference
is internal fragmentation.

## D-004: Phase scaffolding

Directories for later layers exist from Phase 1, but no placeholder implementation
pretends to satisfy a future phase. The aggregate test script detects manifests, so a
layer becomes mandatory as soon as its manifest is added.

## D-005 Scheduling policy defaults and limits

The choices in the Phase 3 design make same-time ordering, feedback scheduling,
context switches, and trace size deterministic. The clock advances in single ticks
so script actions are applied at their exact simulated time.
