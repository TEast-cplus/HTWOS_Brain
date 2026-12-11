from __future__ import annotations

from pathlib import Path
from typing import Optional

from fastapi import FastAPI, Header, HTTPException, Query
from fastapi.responses import FileResponse
from fastapi.staticfiles import StaticFiles

from app import __version__
from app.aggregator import build_task_dashboard, load_demo_dashboard
from app.config import settings
from app.upstream import UpstreamClient

app = FastAPI(
    title="HTWOS Cloud Console",
    description="云端任务监控与管理 — 聚合 Task / M0 / Context / Platform",
    version=__version__,
)

client = UpstreamClient()
static_dir = settings.static_dir


@app.get("/v1/health")
def health() -> dict:
    return {
        "status": "ok",
        "service": "cloud_console",
        "version": __version__,
        "contract": "htwos.cloud.console@0.1.0",
    }


@app.get("/v1/monitor/upstream")
async def monitor_upstream() -> dict:
    return {"success": True, "upstream": await client.upstream_ping()}


@app.get("/v1/monitor/processes")
async def monitor_processes() -> dict:
    return {"success": True, "health": await client.platform_health()}


@app.post("/v1/monitor/tasks")
async def monitor_create_task(
    body: dict,
    x_trace_id: Optional[str] = Header(default=None, alias="X-Trace-Id"),
) -> dict:
    """经 P01 网关下发任务（与 App POST /v1/tasks 同契约）。"""
    result = await client.create_task(body, trace_id=x_trace_id)
    status = int(result.get("http_status") or 0)
    if result.get("success") is False and not result.get("task_id"):
        raise HTTPException(
            status_code=status if status >= 400 else 502,
            detail=result,
        )
    if status >= 400 and not result.get("task_id"):
        raise HTTPException(status_code=status, detail=result)
    return result


@app.get("/v1/monitor/tasks")
async def monitor_tasks(
    robot_id: Optional[str] = None,
    limit: int = Query(50, ge=1, le=200),
    offset: int = Query(0, ge=0),
) -> dict:
    data = await client.task_list(robot_id=robot_id, limit=limit, offset=offset)
    return data


@app.get("/v1/monitor/tasks/{task_id}/dashboard")
async def task_dashboard(task_id: str, demo: bool = Query(False)) -> dict:
    if demo:
        demo_data = load_demo_dashboard(settings.demo_dashboard_path)
        if demo_data:
            return demo_data
    result = await build_task_dashboard(client, task_id, settings.demo_dashboard_path)
    if not result.get("success"):
        raise HTTPException(status_code=404, detail=result)
    return result


@app.get("/v1/monitor/demo")
async def demo_dashboard() -> dict:
    data = load_demo_dashboard(settings.demo_dashboard_path)
    if not data:
        raise HTTPException(status_code=404, detail="demo_dashboard.json missing")
    return data


if static_dir.is_dir():
    app.mount("/assets", StaticFiles(directory=str(static_dir)), name="assets")

    @app.get("/")
    def console_home() -> FileResponse:
        return FileResponse(static_dir / "index.html")