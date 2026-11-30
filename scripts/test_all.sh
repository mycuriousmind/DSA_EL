#!/usr/bin/env sh
set -eu

repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$repo_dir"

make -C "$repo_dir/engine" clean test

if [ -f "$repo_dir/api/pyproject.toml" ] || [ -f "$repo_dir/api/requirements.txt" ]; then
  python_cmd=${PYTHON:-python3}
  if [ -x api/.venv/bin/python ] && [ -z "${PYTHON:-}" ]; then
    python_cmd=api/.venv/bin/python
  fi
  "$python_cmd" -m pytest "$repo_dir/api"
fi

if [ -f "$repo_dir/web/package.json" ]; then
  npm --prefix "$repo_dir/web" test
  npm --prefix "$repo_dir/web" run build
fi
