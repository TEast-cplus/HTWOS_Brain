#!/usr/bin/env python3
"""
Robot OS V1.0 联调集成测试（HTW-ROS-STD-001 §16）
依赖：栈已启动（scripts/integration/start_stack.ps1）或仅测可达服务。
"""
from __future__ import annotations

import argparse
import json
import sys
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Callable


@dataclass
class Case:
    case_id: str
    name: str
    optional: bool
    run: Callable[[dict[str, str]], None]


def load_ports(repo_root: Path) -> dict[str, str]:
    path = repo_root / "deployment" / "ros_v1_ports.json"
    with path.open(encoding="utf-8") as handle:
        data = json.load(handle)
    return data["services"]


def http_json(
    url: str,
    method: str = "GET",
    body: dict | None = None,
    extra_headers: dict[str, str] | None = None,
    timeout_sec: float = 5.0,
) -> tuple[int, Any]:
    payload = None
    headers = {"Accept": "application/json"}
    if extra_headers:
        headers.update(extra_headers)
    if body is not None:
        payload = json.dumps(body).encode("utf-8")
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(url, data=payload, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=timeout_sec) as resp:
            raw = resp.read().decode("utf-8")
            return resp.status, json.loads(raw) if raw else {}
    except urllib.error.HTTPError as exc:
        raw = exc.read().decode("utf-8")
        try:
            parsed = json.loads(raw) if raw else {}
        except json.JSONDecodeError:
            parsed = {"raw": raw}
        return exc.code, parsed


def assert_ok(status: int, data: Any, extra: str = "") -> None:
    if status != 200:
        raise AssertionError(f"expected 200 got {status} {data} {extra}")


def e2e_task_body(*, robot_id: str, content: str, trace_id: str) -> dict[str, Any]:
    return {
        "robot_id": robot_id,
        "trace_id": trace_id,
        "source": {
            "channel": "integration",
            "application": "ros_v1_stack_test",
            "user_id": "it",
        },
        "input": {"type": "text", "content": content},
        "constraints": {"deadline_ms": 120_000, "max_retry": 1},
    }


def wait_task_succeeded(service_base: str, task_id: str, poll_timeout_sec: float = 90.0) -> dict[str, Any]:
    deadline = time.time() + poll_timeout_sec
    last: dict[str, Any] = {}
    while time.time() < deadline:
        st, status = http_json(
            f"{service_base}/v1/tasks/{task_id}",
            timeout_sec=30.0,
        )
        if st != 200:
            raise AssertionError(f"task poll failed {st} {status}")
        last = status
        state = status.get("state", "")
        if state in ("SUCCEEDED", "FAILED", "REJECTED", "CANCELED"):
            break
        time.sleep(0.2)
    if last.get("state") != "SUCCEEDED":
        raise AssertionError(f"expected SUCCEEDED got {last.get('state')} {last}")
    return last


def build_cases() -> list[Case]:
    def it01(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-platform']}/v1/health")
        assert_ok(st, data)
        assert data.get("process_id") == "P09"

    def it02(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-platform']}/v1/processes")
        assert_ok(st, data)
        assert len(data.get("processes", [])) >= 9

    def it03(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-platform']}/v1/processes/health/all")
        assert_ok(st, data)
        procs = data.get("processes", [])
        required = {"P01", "P04", "P08", "P09"}
        seen = {p.get("process_id") for p in procs}
        missing = required - seen
        if missing:
            raise AssertionError(f"missing process rows: {missing}")

    def it04(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-gateway']}/v1/health")
        assert_ok(st, data)
        assert data.get("process_id") == "P01"

    def it05(services: dict[str, str]) -> None:
        body = {
            "robot_id": "r-int",
            "goal": {"text": "integration smoke"},
            "trace_id": "trace-int-001",
            "request_id": "req-int-001",
        }
        st, data = http_json(
            f"{services['robot-gateway']}/v1/tasks", method="POST", body=body
        )
        if st not in (200, 201, 202):
            raise AssertionError(f"task create failed {st} {data}")
        assert "task_id" in data or data.get("success")

    def it06(services: dict[str, str]) -> None:
        chunk = {
            "coordinate_frame": "base_link",
            "validity_duration_ms": 800,
            "target_state": {"linear_velocity_mps": 0.3},
        }
        st, data = http_json(
            f"{services['robot-control']}/v1/actions/chunks/validate",
            method="POST",
            body=chunk,
        )
        assert_ok(st, data)
        assert data.get("allowed") is True

    def it07(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['model-runtime']}/v1/models")
        assert_ok(st, data)
        ids = {m.get("model_id") for m in data.get("models", [])}
        assert "yolo.detect.v1" in ids

    def it08(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-capability']}/v1/health")
        assert_ok(st, data)

    def it09(services: dict[str, str]) -> None:
        st, _ = http_json(
            f"{services['robot-data']}/v1/records/events",
            method="POST",
            body={"category": "integration", "trace_id": "trace-int-001"},
        )
        if st not in (200, 202):
            raise AssertionError(f"data record failed {st}")

    def it10(services: dict[str, str]) -> None:
        st, data = http_json(f"{services['robot-skill-runtime']}/v1/health")
        assert_ok(st, data)

    def it11(services: dict[str, str]) -> None:
        body = e2e_task_body(
            robot_id="r-e2e",
            content="integration observe pipeline",
            trace_id="trace-it11",
        )
        st, data = http_json(
            f"{services['task_service_cpp']}/v1/tasks",
            method="POST",
            body=body,
            timeout_sec=130.0,
        )
        if st not in (200, 201, 202):
            raise AssertionError(f"task create failed {st} {data}")
        task_id = data.get("task_id")
        if not task_id:
            raise AssertionError(f"no task_id in {data}")
        wait_task_succeeded(services["task_service_cpp"], task_id)

    def it14(services: dict[str, str]) -> None:
        trace_id = "trace-it14"
        body = e2e_task_body(
            robot_id="r-gw-e2e",
            content="gateway e2e observe pipeline",
            trace_id=trace_id,
        )
        gw = services["robot-gateway"]
        st, data = http_json(
            f"{gw}/v1/tasks",
            method="POST",
            body=body,
            extra_headers={"X-Trace-Id": trace_id},
            timeout_sec=130.0,
        )
        if st not in (200, 201, 202):
            raise AssertionError(f"gateway task create failed {st} {data}")
        task_id = data.get("task_id")
        if not task_id:
            raise AssertionError(f"no task_id in {data}")
        final = wait_task_succeeded(gw, task_id)
        if final.get("trace_id") and final.get("trace_id") != trace_id:
            raise AssertionError(f"trace_id mismatch {final}")

    def it15(services: dict[str, str]) -> None:
        ctl = services["robot-control"]
        payload = {
            "chunk": {
                "coordinate_frame": "base_link",
                "validity_duration_ms": 50,
                "issued_at": {"monotonic_ns": 1_000_000_000},
                "target_state": {"linear_velocity_mps": 0.1},
            },
            "validation_context": {"now_monotonic_ns": 1_200_000_000},
        }
        st, data = http_json(
            f"{ctl}/v1/actions/chunks/validate", method="POST", body=payload
        )
        assert_ok(st, data)
        if data.get("allowed") is not False:
            raise AssertionError(f"expected stale rejection {data}")
        code = (data.get("error") or {}).get("code")
        if code != "E-SAF-0008":
            raise AssertionError(f"expected E-SAF-0008 got {code}")

    def it16(services: dict[str, str]) -> None:
        ctl = services["robot-control"]
        st, adapted = http_json(
            f"{ctl}/v1/actions/chunks/adapt",
            method="POST",
            body={"target_state": {"linear_velocity_mps": 0.0}},
        )
        assert_ok(st, adapted)
        mono = adapted["issued_at"]["monotonic_ns"]
        ctx_body = {
            "chunk": adapted,
            "validation_context": {"now_monotonic_ns": mono + 5_000_000},
        }
        st, ok = http_json(
            f"{ctl}/v1/actions/chunks/validate", method="POST", body=ctx_body
        )
        assert_ok(st, ok)
        if not ok.get("allowed"):
            raise AssertionError(ok)
        http_json(f"{ctl}/v1/safety/emergency_stop", method="POST", body={})
        st, denied = http_json(
            f"{ctl}/v1/actions/chunks/validate", method="POST", body=ctx_body
        )
        assert_ok(st, denied)
        if denied.get("allowed"):
            raise AssertionError(denied)
        http_json(
            f"{ctl}/v1/safety/recover",
            method="POST",
            body={"safety_state": "normal"},
        )
        st, ok2 = http_json(
            f"{ctl}/v1/actions/chunks/validate", method="POST", body=ctx_body
        )
        assert_ok(st, ok2)
        if not ok2.get("allowed"):
            raise AssertionError(ok2)

    def it13(services: dict[str, str]) -> None:
        body = {
            "robot_id": "robot-001",
            "trace_id": "trace-it13",
            "input": {
                "camera_id": "front",
                "_postconditions": {"scene_captured": True},
            },
            "test_mode": True,
        }
        headers = {"X-Auth-Scope": "dev.skill.invoke,app.skill.read"}
        st, data = http_json(
            f"{services['robot-skill-runtime']}/v1/skills/observe_scene/instances",
            method="POST",
            body=body,
            extra_headers=headers,
        )
        if st not in (200, 202):
            raise AssertionError(f"skill instance failed {st} {data}")
        instance_id = data.get("instance_id")
        if not instance_id:
            raise AssertionError(data)
        deadline = time.time() + 60.0
        final = {}
        while time.time() < deadline:
            st2, final = http_json(
                f"{services['robot-skill-runtime']}/v1/skills/instances/{instance_id}",
                extra_headers=headers,
            )
            if st2 != 200:
                raise AssertionError(final)
            if final.get("state") in ("SUCCEEDED", "FAILED", "CANCELED"):
                break
            time.sleep(0.1)
        if final.get("state") != "SUCCEEDED":
            raise AssertionError(f"skill did not succeed with capability chain: {final}")

    def it12(services: dict[str, str]) -> None:
        body = {
            "robot_id": "r-e2e-nav",
            "input": {"type": "text", "content": "navigate to kitchen"},
        }
        st, plan = http_json(
            f"{services['robot-intelligence']}/v1/intelligence/plan",
            method="POST",
            body=body,
        )
        assert_ok(st, plan)
        if not plan.get("success"):
            raise AssertionError(plan)
        steps = plan.get("steps", [])
        if len(steps) < 2:
            raise AssertionError(f"nav plan expected >=2 steps {plan}")
        skill_ids = {s.get("skill_id") for s in steps}
        if "navigate_to" not in skill_ids:
            raise AssertionError(f"missing navigate_to {skill_ids}")

    optional_map = {
        "IT-03": False,
        "IT-09": True,
    }

    specs = [
        ("IT-01", "platform health P09", False, it01),
        ("IT-02", "platform lists 9 processes", False, it02),
        ("IT-03", "platform health all", False, it03),
        ("IT-04", "gateway health P01", False, it04),
        ("IT-05", "gateway proxy create task", False, it05),
        ("IT-06", "control action validate", False, it06),
        ("IT-07", "model registry seed", False, it07),
        ("IT-08", "capability health", False, it08),
        ("IT-09", "data record event", True, it09),
        ("IT-10", "skill health", False, it10),
        ("IT-11", "task auto-plan execute observe_scene", False, it11),
        ("IT-12", "intelligence nav plan graph", False, it12),
        ("IT-13", "skill observe_scene invokes capability", False, it13),
        ("IT-14", "gateway e2e plan skill control succeeded", False, it14),
        ("IT-15", "control rejects stale action chunk", False, it15),
        ("IT-16", "estop blocks then recover allows validate", False, it16),
    ]
    return [Case(cid, name, optional_map.get(cid, opt), fn) for cid, name, opt, fn in specs]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo-root", type=Path, required=True)
    args = parser.parse_args()
    services = load_ports(args.repo_root)
    cases = build_cases()
    passed = failed = skipped = 0
    lines = []
    for case in cases:
        try:
            case.run(services)
            passed += 1
            lines.append(f"PASS {case.case_id} {case.name}")
        except (AssertionError, urllib.error.URLError, TimeoutError) as exc:
            if case.optional:
                skipped += 1
                lines.append(f"SKIP {case.case_id} {case.name}: {exc}")
            else:
                failed += 1
                lines.append(f"FAIL {case.case_id} {case.name}: {exc}")
    report = {
        "passed": passed,
        "failed": failed,
        "skipped": skipped,
        "total": len(cases),
        "pass_rate_pct": round(100.0 * passed / len(cases), 2),
        "lines": lines,
    }
    out = args.repo_root / "deployment" / "runtime" / "integration_report.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    print("\n".join(lines))
    print(
        f"\nSummary: {passed} passed, {failed} failed, {skipped} skipped "
        f"({report['pass_rate_pct']}% counted pass)"
    )
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())