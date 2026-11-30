#!/usr/bin/env sh
set -eu

repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$repo_dir"
make -C engine

python_cmd=${PYTHON:-python3}
if [ -x api/.venv/bin/python ] && [ -z "${PYTHON:-}" ]; then
  python_cmd=api/.venv/bin/python
fi
if ! "$python_cmd" -c 'import uvicorn, fastapi' || [ ! -d web/node_modules ]; then
  echo "Install the Python and web dependencies listed in README.md."
  exit 1
fi

"$python_cmd" -m uvicorn api.app:app --host 127.0.0.1 --port 8000 &
api_pid=$!
cleanup() {
  kill "$api_pid" 2>/dev/null || true
  wait "$api_pid" 2>/dev/null || true
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
npm --prefix web run dev
