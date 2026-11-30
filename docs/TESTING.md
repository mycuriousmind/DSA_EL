# Testing

`make -C engine test` compiles with C11, all warnings enabled as errors, and runs the
minimal in-repo harness. `make -C engine sanitize` runs the same suite under ASan and
UBSan where supported. `scripts/test_all.sh` is the repository-wide CI entry point.

Hand-worked algorithm fixtures are added with their owning implementation phase so
expected results are committed alongside the code that consumes them.
