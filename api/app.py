import json
import os
import subprocess
from pathlib import Path
from typing import Any

from fastapi import FastAPI
from fastapi.responses import JSONResponse
from pydantic import BaseModel, ConfigDict, Field

app = FastAPI(title="OSim")
ENGINE = Path(__file__).resolve().parents[1] / "engine" / "build" / (
    "osim_engine.exe" if os.name == "nt" else "osim_engine"
)
MAX_REQUEST_BYTES = 1024 * 1024
ENGINE_TIMEOUT = 15


class Payload(BaseModel):
    model_config = ConfigDict(extra="forbid")

    config: dict[str, Any] = Field(default_factory=dict)
    input: dict[str, Any]


def failure(status: int, code: str, message: str) -> JSONResponse:
    return JSONResponse(
        status_code=status,
        content={
            "ok": False, "result": None, "metrics": None, "steps": [],
            "error": {"code": code, "message": message},
        },
    )


@app.get("/api/health")
def health() -> dict[str, bool]:
    return {"ok": ENGINE.is_file()}


@app.post("/api/{module}/{action}", response_model=None)
def simulate(module: str, action: str, payload: Payload) -> JSONResponse:
    try:
        request = json.dumps(
            {"module": module, "action": action, **payload.model_dump()}, allow_nan=False
        ).encode()
    except (ValueError, RecursionError):
        return failure(422, "INVALID_INPUT", "The request cannot be represented as engine JSON.")
    if len(request) > MAX_REQUEST_BYTES:
        return failure(413, "INVALID_INPUT", "The engine accepts requests up to 1 MiB.")
    try:
        completed = subprocess.run(
            [str(ENGINE)], input=request, capture_output=True, timeout=ENGINE_TIMEOUT,
            check=True,
        )
        response = json.loads(completed.stdout)
        if not isinstance(response, dict) or not isinstance(response.get("ok"), bool):
            raise ValueError("Invalid engine envelope")
    except FileNotFoundError:
        return failure(503, "ENGINE_UNAVAILABLE", "Build the C engine with make -C engine.")
    except subprocess.TimeoutExpired:
        return failure(504, "ENGINE_TIMEOUT", "The simulation took too long. Try a shorter workload.")
    except (OSError, subprocess.CalledProcessError, ValueError, RecursionError):
        return failure(502, "ENGINE_ERROR", "The C engine did not return a usable response.")
    if response["ok"]:
        return JSONResponse(response)
    error = response.get("error")
    code = error.get("code") if isinstance(error, dict) else None
    if code in ("UNKNOWN_MODULE", "UNKNOWN_ACTION"):
        status = 404
    elif code in ("INVALID_INPUT", "INVALID_JSON"):
        status = 422
    else:
        status = 502
    return JSONResponse(response, status_code=status)
