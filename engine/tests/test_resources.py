import json
from pathlib import Path

def verify_resources(engine, call):
    fixtures = json.loads((Path(__file__).parent / "fixtures/resources.json").read_text())

    def request(module, action, inputs, **config):
        result = call(engine, {"module": module, "action": action, "config": config, "input": inputs})
        assert result["ok"], result
        return result

    paging = fixtures["paging"]
    result = request("memory", "paging", paging, algorithm="LRU")
    assert [r["metrics"]["faults"] for r in result["result"]["comparison"]] == paging["faults"]
    assert result["result"]["belady"] == {"frames": [3, 4], "faults": [9, 10]}
    assert result["metrics"]["hits"] + result["metrics"]["faults"] == len(paging["references"])
    assert any(s["state"]["victim"] is not None for s in result["steps"])

    contiguous = fixtures["contiguous"]
    for policy, address in zip(("FIRST", "BEST", "WORST"), contiguous["addresses"]):
        result = request("memory", "contiguous", contiguous, policy=policy)
        for step in result["steps"]:
            blocks = step["state"]["blocks"]
            assert sum(block["size"] for block in blocks) == contiguous["total"]
            assert all(a["address"] + a["size"] == b["address"] for a, b in zip(blocks, blocks[1:]))
        block = next(b for b in result["steps"][-1]["state"]["blocks"] if b["pid"] == 5)
        assert block["address"] == address
    exact = request("memory", "contiguous", {"total": 8, "requests": [
        {"op": "ALLOC", "pid": 1, "size": 8},
        {"op": "ALLOC", "pid": 2, "size": 1},
        {"op": "FREE", "pid": 1},
    ]})
    assert exact["metrics"]["free_units"] == 8 and exact["metrics"]["failures"] == 1
    result = request("memory", "buddy", {"total": 32, "requests": [
        {"op": "ALLOC", "pid": 1, "size": 1},
        {"op": "ALLOC", "pid": 2, "size": 3},
        {"op": "FREE", "pid": 1},
        {"op": "FREE", "pid": 2},
    ]})
    events = [s["event"] for s in result["steps"]]
    assert events.count("SPLIT") == events.count("MERGE") == 5
    assert result["metrics"]["free_units"] == 32
    assert max(s["state"]["metrics"]["internal_fragmentation"] for s in result["steps"]) == 1
    for step in result["steps"]:
        snapshot = step["state"]
        free_by_list = sorted((address, order["size"]) for order in snapshot["free_orders"] for address in order["addresses"])
        assert free_by_list == sorted((b["address"], b["size"]) for b in snapshot["blocks"] if b["pid"] is None)
    result = call(engine, {"module": "memory", "action": "buddy", "input": {"total": 12, "requests": []}})
    assert result["error"]["code"] == "INVALID_INPUT"

    cycle = fixtures["cycle"]
    detected = request("deadlock", "detect", cycle)["result"]
    assert detected["after"]["check"]["unfinished"] == [0, 1]
    assert detected["graph"]["cycle"] == [0, 3, 1, 2, 0]
    multi = request("deadlock", "detect", {**cycle, "available": [0, 1]})["result"]
    assert multi["graph"]["multi_instance"] and multi["graph"]["cycle"]
    assert multi["after"]["check"]["safe"]
    multi_stuck = request("deadlock", "detect", {**cycle, "allocation": [[2, 0], [0, 2]]})["result"]
    assert multi_stuck["graph"]["multi_instance"] and not multi_stuck["after"]["check"]["safe"]
    no_cycle = request("deadlock", "detect", {**cycle, "request": [[0, 1], [0, 0]]})["result"]
    assert not no_cycle["graph"]["cycle"] and no_cycle["after"]["check"]["safe"]

    banker = fixtures["banker"]
    safe = request("deadlock", "banker", banker)["result"]
    assert safe["after"]["check"]["sequence"] == [1, 3, 4, 0, 2]
    denial = request("deadlock", "banker", {**banker, "claim": {"pid": 4, "resources": [3, 3, 0]}})["result"]
    assert not denial["applied"] and "unsafe" in denial["reason"]
    assert denial["before"] == denial["after"]
    grant = request("deadlock", "banker", {**banker, "claim": {"pid": 1, "resources": [1, 0, 2]}})["result"]
    assert grant["applied"] and grant["after"]["matrix"]["available"] == [2, 3, 0]
    for recovery in (
        {"strategy": "TERMINATE_ONE"}, {"strategy": "TERMINATE_ALL"},
        {"strategy": "PREEMPT", "pid": 0, "resource": 0, "amount": 1},
    ):
        result = request("deadlock", "recover", {**cycle, "recovery": recovery})["result"]
        assert result["applied"] and not result["before"]["check"]["safe"] and result["after"]["check"]["safe"]

    for kind in ("QUEUE", "PRIORITY", "LRU"):
        points = request("showdown", "showdown", {"kind": kind, "n": 100000})["result"]["points"]
        assert [p["n"] for p in points] == [100, 1000, 10000, 100000]
        for point in points:
            first, second = point["implementations"]
            assert first["checksum"] == second["checksum"]
            for row in (first, second):
                assert row["operations"] == sum(row[f] for f in ("comparisons", "swaps", "pointer_moves", "node_visits"))
                assert row["operations"] > 0 and row["milliseconds"] >= 0
    comparison = request("scheduling", "compare", {"processes": [
        {"pid": 1, "arrival": 0, "bursts": [5]}, {"pid": 2, "arrival": 1, "bursts": [2]},
    ]})["result"]["comparison"]
    assert len(comparison) == 7
    assert next(row["metrics"]["preemptions"] for row in comparison if row["algorithm"] == "SRTF") == 1
