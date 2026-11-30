# OSim

OSim is an interactive, simulation-only operating-system process and resource
management teaching tool. The C11 engine computes all algorithms and emits complete
step snapshots; FastAPI transports JSON; React replays the trace.

## Current dashboards

CPU Scheduling supports all seven engine policies, an editable workload, an
animated CPU timeline, live queues, and timing charts. Process Management adds
a state diagram, PCB inspection, and scripted actions at the current replay tick.

- **Memory** compares contiguous fit policies and page replacement, replays buddy
  splits and merges, and includes a FIFO Belady's anomaly demo.
- **Deadlock** pairs a resource allocation graph with matrix detection, Banker's
  safety and request checks, and recovery snapshots.
- **Performance & DSA** compares the CPU schedulers on shared inputs, measures
  data-structure operations at multiple workload sizes, and replays heap, ring,
  and LRU snapshots.

## Run the web app

Install Make, GCC or Clang, Python 3.10 or newer, and Node.js 22 or newer.

### Windows PowerShell

From the repository root, install dependencies and start the API.

```powershell
make -C engine
python -m venv api/.venv
api/.venv/Scripts/python.exe -m pip install -r api/requirements.txt
npm.cmd --prefix web ci
api/.venv/Scripts/python.exe -m uvicorn api.app:app --host 127.0.0.1 --port 8000
```

In a second PowerShell window at the repository root, run:

```powershell
npm.cmd --prefix web run dev
```

### Linux, macOS, or WSL

```sh
python3 -m venv api/.venv
api/.venv/bin/python -m pip install -r api/requirements.txt
npm --prefix web ci
sh scripts/dev.sh
```

Open [the local simulator](http://127.0.0.1:5173). CPU Scheduling loads a sample
automatically. Choose another sample or edit the workload and select
**Run simulation**. In Process Management, pause at a tick and use
**Scripted Actions** to apply a create, terminate, or priority change.

## Test the web app

On Windows PowerShell:

```powershell
make -C engine test
api/.venv/Scripts/python.exe -m pytest api
npm.cmd --prefix web test
npm.cmd --prefix web run build
```

On Linux, macOS, or WSL, run `sh scripts/test_all.sh`.

## Build the CLI

The C build requires GCC or Clang and Make. The CLI fixtures also use Python 3.

```sh
make -C engine
make -C engine test
```

See `docs/DESIGN.md` for the request schema and `docs/TESTING.md` for the
hand-worked fixtures. Disk and file-system simulation, multicore scheduling,
and real kernel integration are future scope.
