from __future__ import annotations

from typing import Any, Dict, List, Optional, Tuple

import httpx

from app.config import settings


class UpstreamClient:
    def __init__(self) -> None:
        self._timeout = settings.http_timeout_sec

    async def _get(
        self, url: str, headers: dict[str, str] | None = None
    ) -> tuple[int, Any | None]:
        try:
            async with httpx.AsyncClient(timeout=self._timeout) as client:
                resp = await client.get(url, headers=headers or None)
                if resp.status_code >= 400:
                    return resp.status_code, None
                return resp.status_code, resp.json()
        except (httpx.HTTPError, ValueError):
            return 0, None

    async def _post(
        self, url: str, body: dict[str, Any], headers: dict[str, str] | None = None
    ) -> tuple[int, Any | None]:
        hdrs = {"Content-Type": "application/json"}
        if headers:
            hdrs.update(headers)
        timeout = max(self._timeout, 120.0)
        try:
            async with httpx.AsyncClient(timeout=timeout) as client:
                resp = await client.post(url, json=body, headers=hdrs)
                data: Any | None = None
                if resp.content:
                    try:
                        data = resp.json()
                    except ValueError:
                        data = {"raw": resp.text}
                return resp.status_code, data
        except httpx.HTTPError:
            return 0, None

    @staticmethod
    def _normalize_create_task_response(
        data: Any | None, code: int, via: str
    ) -> dict[str, Any]:
        if not data:
            return {
                "success": False,
                "http_status": code,
                "error": {"code": "UPSTREAM", "message": f"{via} HTTP {code}"},
            }
        if code >= 400:
            out = (
                dict(data)
                if isinstance(data, dict)
                else {"error": data}
            )
            out.setdefault("success", False)
            out["http_status"] = code
            out["upstream"] = via
            return out
        if not isinstance(data, dict):
            return {
                "success": True,
                "http_status": code,
                "upstream": via,
                "body": data,
            }
        out = dict(data)
        out.setdefault("success", True)
        out["http_status"] = code
        out["upstream"] = via
        if not out.get("task_id") and isinstance(out.get("task"), dict):
            nested = out["task"]
            if nested.get("task_id"):
                out["task_id"] = nested["task_id"]
        if not out.get("state") and out.get("status"):
            out["state"] = out["status"]
        return out

    async def create_task(
        self, body: dict[str, Any], trace_id: str | None = None
    ) -> dict[str, Any]:
        headers: dict[str, str] = {}
        if trace_id:
            headers["X-Trace-Id"] = trace_id
        code, data = await self._post(
            f"{settings.gateway_url}/v1/tasks", body, headers=headers
        )
        if code and code < 400:
            return self._normalize_create_task_response(data, code, "gateway")

        # 网关未起（HTTP 0）或 5xx 时回退直连 Task，避免云端「已提交」但任务未创建
        fallback_code, fallback_data = await self._post(
            f"{settings.task_url}/v1/tasks", body, headers=headers
        )
        if fallback_code and fallback_code < 400:
            result = self._normalize_create_task_response(
                fallback_data, fallback_code, "task_direct"
            )
            if code == 0:
                result["gateway_unreachable"] = True
                result.setdefault(
                    "warning",
                    "P01 网关不可达，已直连 Task 服务；请执行 ./htwos.sh start 启动完整栈",
                )
            return result

        if data is not None and code:
            return self._normalize_create_task_response(data, code, "gateway")
        return self._normalize_create_task_response(
            fallback_data, fallback_code, "task_direct"
        )

    def _merge_tasks_from_m0(
        self, items: list[dict[str, Any]], m0_events: list[dict[str, Any]]
    ) -> list[dict[str, Any]]:
        known = {row.get("task_id") for row in items if row.get("task_id")}
        meta: dict[str, dict[str, Any]] = {}
        task_event_types = {
            "task.created",
            "task.failed",
            "task.succeeded",
            "task.canceled",
            "task.state",
        }
        for event in m0_events:
            task_id = event.get("task_id") or ""
            if not task_id or task_id == "-":
                continue
            event_type = event.get("event_type") or ""
            if event_type not in task_event_types:
                continue
            row = meta.setdefault(
                task_id,
                {
                    "task_id": task_id,
                    "robot_id": event.get("robot_id") or "-",
                    "goal": (event.get("payload") or {}).get("goal", ""),
                    "state": "UNKNOWN",
                    "trace_id": event.get("trace_id"),
                    "occurred_at_ms": event.get("occurred_at_ms", 0),
                    "_from_m0": True,
                },
            )
            if event.get("robot_id"):
                row["robot_id"] = event["robot_id"]
            payload = event.get("payload") or {}
            if payload.get("goal"):
                row["goal"] = payload["goal"]
            if payload.get("state"):
                row["state"] = payload["state"]
            if event_type == "task.created" and not row.get("goal"):
                row["goal"] = payload.get("goal", row.get("goal", ""))
            if event_type == "task.failed":
                row["state"] = "FAILED"
            elif event_type == "task.succeeded":
                row["state"] = "SUCCEEDED"
            elif event_type == "task.canceled":
                row["state"] = "CANCELED"
            occurred = int(event.get("occurred_at_ms") or 0)
            if occurred >= int(row.get("occurred_at_ms") or 0):
                row["occurred_at_ms"] = occurred
        merged = list(items)
        for task_id, row in meta.items():
            if task_id in known:
                continue
            merged.append(row)
        merged.sort(
            key=lambda r: (
                int(r.get("occurred_at_ms") or 0),
                r.get("task_id") or "",
            ),
            reverse=True,
        )
        return merged

    async def task_list(
        self, robot_id: str | None = None, limit: int = 50, offset: int = 0
    ) -> dict[str, Any]:
        q = f"limit={limit}&offset={offset}"
        if robot_id:
            q += f"&robot_id={robot_id}"
        data: dict[str, Any] | None = None
        for base in (settings.gateway_url, settings.task_url):
            code, payload = await self._get(f"{base}/v1/tasks?{q}")
            if payload and payload.get("success") is not False and "items" in payload:
                data = payload
                break
            if payload and "items" in payload:
                data = {"success": True, **payload}
                break
        items = list((data or {}).get("items") or [])
        m0_events = await self.m0_events(limit=max(limit * 20, 500))
        if robot_id:
            m0_events = [
                e for e in m0_events if (e.get("robot_id") in ("", "-", robot_id))
            ]
        merged = self._merge_tasks_from_m0(items, m0_events)
        if not merged and not data:
            return {"success": False, "items": [], "total": 0}
        page = merged[offset : offset + limit] if offset else merged[:limit]
        return {
            "success": True,
            "items": page,
            "total": len(merged),
            "merged_from_m0": len(merged) > len(items),
        }

    async def task_detail(self, task_id: str) -> dict[str, Any] | None:
        for base in (settings.gateway_url, settings.task_url):
            _, data = await self._get(f"{base}/v1/tasks/{task_id}")
            if data and data.get("task_id"):
                return data
        return None

    async def task_status(self, task_id: str) -> dict[str, Any] | None:
        for base in (settings.gateway_url, settings.task_url):
            _, data = await self._get(f"{base}/v1/tasks/{task_id}/status")
            if data and data.get("task_id"):
                return data
        return None

    async def task_events(self, task_id: str) -> list[dict[str, Any]]:
        _, data = await self._get(f"{settings.task_url}/v1/tasks/{task_id}/events")
        if not data:
            return []
        if isinstance(data, list):
            return data
        items = data.get("items") or data.get("events") or []
        return list(items)

    async def m0_events(
        self,
        task_id: str | None = None,
        trace_id: str | None = None,
        limit: int = 500,
    ) -> list[dict[str, Any]]:
        parts = [f"limit={limit}"]
        if task_id:
            parts.append(f"task_id={task_id}")
        if trace_id:
            parts.append(f"trace_id={trace_id}")
        _, data = await self._get(f"{settings.event_bus_url}/v1/events?{'&'.join(parts)}")
        if not data:
            return []
        return list(data.get("events") or [])

    async def execution_chain(self, trace_id: str, limit: int = 500) -> dict[str, Any]:
        _, data = await self._get(
            f"{settings.event_bus_url}/v1/execution-chain?trace_id={trace_id}&limit={limit}"
        )
        return data or {"trace_id": trace_id, "events": []}

    async def context(self, task_id: str) -> dict[str, Any] | None:
        _, data = await self._get(f"{settings.context_url}/v1/context/{task_id}")
        if data and data.get("context"):
            return data["context"]
        return None

    async def skill_manifest(self, skill_name: str) -> dict[str, Any] | None:
        if not skill_name:
            return None
        scope = "app.skill.read,dev.skill.invoke"
        url = f"{settings.skill_url}/v1/skills/{skill_name}"
        code, data = await self._get(url, headers={"X-Auth-Scope": scope})
        if code == 200 and isinstance(data, dict):
            return data
        return None

    async def agent_status(self, task_id: str) -> dict[str, Any] | None:
        agent_id = f"agent-{task_id}"
        _, data = await self._get(f"{settings.intelligence_url}/v1/agent/{agent_id}/status")
        return data

    async def platform_health(self) -> dict[str, Any]:
        _, data = await self._get(f"{settings.platform_url}/v1/processes/health/all")
        return data or {}

    async def upstream_ping(self) -> dict[str, bool]:
        checks: dict[str, bool] = {}
        for name, url in (
            ("gateway", f"{settings.gateway_url}/v1/health"),
            ("task", f"{settings.task_url}/v1/health"),
            ("event_bus", f"{settings.event_bus_url}/v1/health"),
            ("context", f"{settings.context_url}/v1/health"),
            ("skill", f"{settings.skill_url}/v1/health"),
            ("platform", f"{settings.platform_url}/v1/health"),
        ):
            code, _ = await self._get(url)
            checks[name] = code == 200
        return checks