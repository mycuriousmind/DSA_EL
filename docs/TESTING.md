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
