import json
import math
import subprocess
import sys
from pathlib import Path


def call(engine, request):
    payload = request if isinstance(request, bytes) else json.dumps(request).encode()
    result = subprocess.run(
        [engine], input=payload, capture_output=True, check=True, timeout=25
    )
    assert not result.stderr, result.stderr.decode()
    return json.loads(result.stdout)


def verify_state(state):
    groups = {
        "READY": state["ready"],
        "WAITING": state["waiting"],
        "RUNNING": [] if state["running"] is None else [state["running"]],
        "TERMINATED": state["terminated"],
    }
    for name, pids in groups.items():
        expected = [p["pid"] for p in state["processes"] if p["state"] == name]
        assert sorted(expected) == sorted(pids), (state, name)
    assert state["ready"] == [pid for q in state["queues"] for pid in q["items"]]


def verify_case(engine, processes, case):
    request = {
        "module": "process" if "events" in case else "scheduling",
        "action": "simulate",
        "config": case["config"],
        "input": {"processes": processes, "events": case.get("events", [])},
    }
    response = call(engine, request)
    assert response["ok"], response
    result, metrics, steps = (response[key] for key in ("result", "metrics", "steps"))
    actual = [[g.get("pid", g["kind"]), g["end"] - g["start"]] for g in result["gantt"]]
    assert actual == case["cpu"], (case, actual)
    assert [p["waiting"] for p in result["processes"]] == case["waiting"], case
    assert math.isclose(metrics["average_waiting"], sum(case["waiting"]) / len(case["waiting"]))
    assert metrics["makespan"] == metrics["busy_time"] + metrics["idle_time"] + metrics["context_switch_time"]
    assert all(
        p["turnaround"] == p["cpu_time"] + p["io_time"] + p["waiting"]
        for p in result["processes"]
    )
    timeline = [s["t"] for s in steps]
    assert timeline == sorted(timeline)
    for step in steps:
        verify_state(step["state"])
        if step["event"] == "IO_COMPLETE":
            assert step["state"]["pid"] in step["state"]["ready"]
    events = [[s["event"], s["state"].get("pid"), s["t"]] for s in steps]
    for expected in case.get("events_expected", []):
        assert expected in events, (case, expected)
    if "dispatch" in case:
        assert [pid for event, pid, _ in events if event == "DISPATCH"] == case["dispatch"]
    assert response == call(engine, request)


def main():
    executable = Path(sys.argv[1]).resolve()
    if not executable.exists():
        executable = executable.with_suffix(".exe")
    engine = str(executable)
    fixture = Path(__file__).with_name("fixtures") / "scheduling.json"
    fixtures = json.loads(fixture.read_text(encoding="utf-8"))
    textbook = fixtures["textbook"]
    for case in textbook["cases"]:
        verify_case(engine, textbook["processes"], case)
    for case in fixtures["edges"]:
        verify_case(engine, case["processes"], case)
    for destination, allowed in (("RUNNING", False), ("READY", True)):
        response = call(engine, {
            "module": "process", "action": "transition",
            "input": {"from": "WAITING", "to": destination},
        })
        assert response["ok"] and response["result"]["allowed"] is allowed
    for payload in (b"", b'{"input": [1,]}', b'{"input": 01}', b'"bad\x00string"'):
        response = call(engine, payload)
        assert not response["ok"] and response["error"]["code"] == "INVALID_JSON"
    for config in ({"quantum": 0}, {"algorithm": "MLFQ", "quanta": []}):
        response = call(engine, {
            "module": "scheduling", "action": "simulate",
            "config": config, "input": {"processes": []},
        })
        assert not response["ok"] and response["error"]["code"] == "INVALID_INPUT"
    request = {
        "module": "process", "action": "simulate",
        "input": {"processes": [{"pid": 1, "arrival": 0, "bursts": [1, 4, 2]}]},
    }
    baseline = call(engine, request)
    request["input"]["events"] = [{"t": 3, "action": "TERMINATE", "pid": 1}]
    edited = call(engine, request)
    assert edited["ok"] and edited["metrics"]["completed"] == 0
    assert [s for s in baseline["steps"] if s["t"] < 3] == [
        s for s in edited["steps"] if s["t"] < 3
    ]
    process = edited["result"]["processes"][0]
    assert (process["cpu_time"], process["io_time"], process["turnaround"]) == (1, 2, 3)
    assert process["termination"] == "SCRIPT"
    response = call(engine, br'{"module":"\u0070rocess","action":"simulate","input":{"processes":[]}}')
    assert response["ok"] and response["metrics"]["makespan"] == 0
    response = call(engine, {
        "module": "scheduling", "action": "simulate",
        "input": {"processes": [{"pid": 1, "arrival": 10000, "bursts": [1]}]},
    })
    assert not response["ok"] and response["error"]["code"] == "INVALID_INPUT"
    assert response["steps"] == []
    print("Phase 3 CLI fixtures, trace invariants, and validation passed")
    from test_resources import verify_resources
    verify_resources(engine, call)
    print("Memory, deadlock, and performance CLI fixtures passed")


if __name__ == "__main__":
    main()
