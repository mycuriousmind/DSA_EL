#!/usr/bin/env sh
set -eu

repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
make -C "$repo_dir/engine"

if [ ! -f "$repo_dir/api/requirements.txt" ] || [ ! -f "$repo_dir/web/package.json" ]; then
  echo "API and web development servers are introduced in their implementation phases."
  exit 0
fi

echo "Run the API and web development servers in separate terminals."
