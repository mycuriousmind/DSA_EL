from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from api import app as bridge

client = TestClient(bridge.app)


@pytest.mark.parametrize(("path", "inputs", "expected"), [
    ("memory/paging", {"frames": 2, "references": [1, 2, 1]}, {"hits": 1, "faults": 2}),
    ("deadlock/detect", {"available": [0, 0], "allocation": [[1, 0], [0, 1]],
                         "request": [[0, 1], [1, 0]]}, {"safe": False, "unfinished": 2}),
    ("showdown/showdown", {"kind": "QUEUE", "n": 100}, {"workload_size": 100}),
])
def test_resource_modules(path, inputs, expected):
    response = client.post("/api/" + path, json={"input": inputs})
    assert response.status_code == 200
    body = response.json()
    assert body["steps"]
    assert expected.items() <= body["metrics"].items()


def test_simulate():
    response = client.post("/api/scheduling/simulate", json={
        "config": {"algorithm": "SRTF"},
        "input": {"processes": [
            {"pid": 1, "arrival": 0, "bursts": [5]},
            {"pid": 2, "arrival": 1, "bursts": [2]},
        ]},
    })
    assert response.status_code == 200
    body = response.json()
    assert body["metrics"]["preemptions"] == 1
    assert [segment["pid"] for segment in body["result"]["gantt"]] == [1, 2, 1]


def test_request_and_engine_validation():
    route = "/api/scheduling/simulate"
    assert client.post(route, content="{").status_code == 422
    assert client.post(route, json={"input": []}).status_code == 422
    response = client.post(route, json={"config": {"quantum": 0}, "input": {"processes": []}})
    assert response.status_code == 422
    assert response.json()["error"]["code"] == "INVALID_INPUT"


def test_engine_unavailable(monkeypatch, tmp_path):
    monkeypatch.setattr(bridge, "ENGINE", Path(tmp_path) / "missing")
    response = client.post("/api/scheduling/simulate", json={"input": {"processes": []}})
    assert response.status_code == 503
    assert response.json()["error"]["code"] == "ENGINE_UNAVAILABLE"
