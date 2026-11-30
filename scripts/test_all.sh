#!/usr/bin/env sh
set -eu

repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

make -C "$repo_dir/engine" clean test

if [ -f "$repo_dir/api/pyproject.toml" ] || [ -f "$repo_dir/api/requirements.txt" ]; then
  python -m pytest "$repo_dir/api"
fi

if [ -f "$repo_dir/web/package.json" ]; then
  npm --prefix "$repo_dir/web" test -- --run
fi
