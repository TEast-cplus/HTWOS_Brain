from __future__ import annotations

import json
import time
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from app.errors import SkillServiceError
from app.models import CreateInstanceRequest
from app.registry import SkillRegistry
from app.runtime import SkillRuntime


def _wait_terminal(client: TestClient, instance_id: str, headers: dict[str, str], timeout: float = 3.0) -> dict:
    deadline = time.time() + timeout
    last = {}
    while time.time() < deadline:
        r = client.get(f"/v1/skills/instances/{instance_id}", headers=headers)
        assert r.status_code == 200
        last = r.json()
        if last["state"] in {"SUCCEEDED", "FAILED", "CANCELED", "REJECTED"}:
            return last
        time.sleep(0.03)
    return last


class TestSkillApiContract:
    """§2.6 Skill API 与 §2.9 验收断言（可 HTTP 覆盖部分）。"""

    def test_health(self, client: TestClient) -> None:
        r = client.get("/v1/health")
        assert r.status_code == 200
        assert r.json()["service"] == "skill_service"

    def test_list_skills_requires_read_scope(self, client: TestClient) -> None:
        r = client.get("/v1/skills")
        assert r.status_code == 403
        assert r.json()["error"]["code"] == "E-SKILL-0403"

    def test_list_skills_filtered(self, client: TestClient, read_headers: dict[str, str]) -> None:
        r = client.get("/v1/skills", headers=read_headers, params={"robot_id": "robot-001"})
        assert r.status_code == 200
        names = {item["skill_name"] for item in r.json()}
        assert {"observe_scene", "navigate_to", "grasp_object"}.issubset(names)

    def test_get_manifest(self, client: TestClient, read_headers: dict[str, str]) -> None:
        r = client.get("/v1/skills/grasp_object", headers=read_headers)
        assert r.status_code == 200
        body = r.json()
        assert body["skill_name"] == "grasp_object"
        assert "test_hooks" in body
        assert body["recovery"][-1]["action"] == "escalate_to_agent"

    def test_get_manifest_not_found(self, client: TestClient, read_headers: dict[str, str]) -> None:
        r = client.get("/v1/skills/not_exist", headers=read_headers)
        assert r.status_code == 404
        assert r.json()["error"]["code"] == "E-SKILL-0404"

    def test_create_instance_requires_invoke(self, client: TestClient, read_headers: dict[str, str]) -> None:
        r = client.post(
            "/v1/skills/observe_scene/instances",
            headers=read_headers,
            json={"robot_id": "robot-001", "input": {"camera_id": "rgb_front"}},
        )
        assert r.status_code == 403

    def test_create_instance_success(self, client: TestClient, invoke_headers: dict[str, str]) -> None:
        payload = {
            "robot_id": "robot-001",
            "input": {
                "camera_id": "rgb_front",
                "_postconditions": {"scene_captured": True},
            },
        }
        r = client.post("/v1/skills/observe_scene/instances", headers=invoke_headers, json=payload)
        assert r.status_code == 202
        inst = r.json()
        assert inst["instance_id"].startswith("sk-observe_scene-")
        assert inst["trace_id"]
        final = _wait_terminal(client, inst["instance_id"], invoke_headers)
        assert final["state"] == "SUCCEEDED"
        assert final["teardown_called"] is True
        assert final["postconditions_passed"] is True

    def test_input_schema_rejected(self, client: TestClient, invoke_headers: dict[str, str]) -> None:
        r = client.post(
            "/v1/skills/observe_scene/instances",
            headers=invoke_headers,
            json={"robot_id": "robot-001", "input": {}},
        )
        assert r.status_code == 400
        assert r.json()["error"]["code"] == "E-SKILL-0501"

    def test_postcondition_fail_not_succeeded(self, client: TestClient, invoke_headers: dict[str, str]) -> None:
        r = client.post(
            "/v1/skills/navigate_to/instances",
            headers=invoke_headers,
            json={
                "robot_id": "robot-001",
                "input": {"goal_pose": {}, "map_id": "floor-01", "_postconditions": {}},
            },
        )
        assert r.status_code == 202
        inst_id = r.json()["instance_id"]
        final = _wait_terminal(client, inst_id, invoke_headers)
        assert final["state"] == "FAILED"
        assert final["failure"]["code"] == "E-SKILL-0508"

    def test_vla_fallback_traditional(self, client: TestClient, invoke_headers: dict[str, str]) -> None:
        from app.routes import get_runtime

        runtime = get_runtime()
        runtime.capabilities_ready["smolvla_rknn"] = False
        runtime.capabilities_ready["policy.vla_infer"] = False
        try:
            r = client.post(
                "/v1/skills/grasp_object/instances",
                headers=invoke_headers,
                json={
                    "robot_id": "robot-001",
                    "input": {
                        "object_ref": "cup_red",
                        "approach_frame": "tool0",
                        "_postconditions": {"object_in_gripper": True},
                    },
                },
            )
            assert r.status_code == 202
            final = _wait_terminal(client, r.json()["instance_id"], invoke_headers)
            assert final["strategy"] == "traditional_grasp"
            assert final["state"] == "SUCCEEDED"
        finally:
            runtime.capabilities_ready["smolvla_rknn"] = True
            runtime.capabilities_ready["policy.vla_infer"] = True

    def test_cancel_after_chunk(self, client: TestClient, invoke_headers: dict[str, str]) -> None:
        r = client.post(
            "/v1/skills/navigate_to/instances",
            headers=invoke_headers,
            json={
                "robot_id": "robot-001",
                "input": {"goal_pose": {}, "map_id": "floor-01", "_postconditions": {"arrived": True}},
            },
        )
        instance_id = r.json()["instance_id"]
        time.sleep(0.05)
        cr = client.post(f"/v1/skills/instances/{instance_id}/cancel", headers=invoke_headers)
        assert cr.status_code == 200
        final = _wait_terminal(client, instance_id, invoke_headers)
        assert final["state"] in {"CANCELED", "FAILED"}

    def test_cancel_requires_control_scope(self, client: TestClient, read_headers: dict[str, str]) -> None:
        r = client.post("/v1/skills/instances/sk-navigate_to-0001/cancel", headers=read_headers)
        assert r.status_code == 403


class TestRegistryAcceptance:
    def test_ac_s01_missing_test_hooks_rejected(self, tmp_path: Path) -> None:
        bad = {
            "skill_name": "bad_skill",
            "input_schema": {"type": "object"},
            "output_schema": {"type": "object"},
            "permissions": [],
            "timeouts": {"prepare_ms": 1, "execute_ms": 1, "verify_ms": 1, "teardown_ms": 1},
            "recovery": [{"step": "L4", "action": "escalate_to_agent"}],
        }
        path = tmp_path / "bad.json"
        path.write_text(json.dumps(bad), encoding="utf-8")
        with pytest.raises(SkillServiceError) as exc:
            SkillRegistry(tmp_path)
        assert "test_hooks" in exc.value.detail

    def test_ac_s02_offline_cache(self, tmp_path: Path) -> None:
        src = Path(__file__).resolve().parents[1] / "data" / "manifests"
        reg = SkillRegistry(src)
        m = reg.get_manifest("observe_scene")
        assert m["skill_name"] == "observe_scene"

    def test_ac_s04_teardown_releases_leases(self) -> None:
        reg = SkillRegistry(Path(__file__).resolve().parents[1] / "data" / "manifests")
        rt = SkillRuntime(reg)
        inst = rt.create_instance(
            "observe_scene",
            CreateInstanceRequest(
                robot_id="robot-001",
                input={"camera_id": "rgb_front", "_postconditions": {"scene_captured": True}},
            ),
        )
        final = rt.wait_until_terminal(inst.instance_id, timeout_s=2.0)
        assert final.teardown_called
        assert final.leases_held == []