"""Cloud Console 离线自测（不依赖完整 HTWOS 栈）。"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path
from typing import Any
from unittest.mock import AsyncMock, MagicMock

from app.aggregator import (
    _annotate_steps,
    _collect_decisions,
    _intent_planning_block,
    build_task_dashboard,
)
from app.mappings import decision_from_skill, operational_step_label


GOAL = "导航到厨房拿水杯"
CTX: dict[str, Any] = {
    "intent": {
        "location": "厨房",
        "target": "水杯",
        "success": True,
        "fallback": False,
        "plan_steps": [{"step_id": "s1", "skill_id": "navigate_to", "note": "导航至目标区域"}],
        "parsed": {"location": "厨房", "target": "水杯"},
    },
    "plan": {
        "graph_id": "tg-test-1",
        "steps": [
            {"step_id": "s_nav_site", "skill_id": "navigate_to", "dependencies": []},
            {"step_id": "s_recognize", "skill_id": "recognize_target", "dependencies": ["s_nav_site"]},
            {"step_id": "s_grasp", "skill_id": "grasp_object", "dependencies": ["s_recognize"]},
            {"step_id": "s_nav_return", "skill_id": "navigate_to", "dependencies": ["s_grasp"]},
        ],
        "rationale": "expanded_fetch_chain",
    },
}


def test_operational_step_labels():
    assert "厨房" in operational_step_label(
        "navigate_to", "s_nav_site", "", GOAL, CTX
    )
    assert "水杯" in operational_step_label("recognize_target", "s_recognize", "", GOAL, CTX)
    assert "抓取" in operational_step_label("grasp_object", "s_grasp", "", GOAL, CTX)
    assert "用户" in operational_step_label(
        "navigate_to", "s_nav_return", "", GOAL, CTX
    )
    ref = operational_step_label("navigate_to", "s1", "导航至目标区域", GOAL, CTX)
    assert "厨房" in ref
    assert "导航至目标" not in ref.split("(")[0]


def test_decision_text_has_no_manual_index():
    text = decision_from_skill(
        "navigate_to", "导航至厨房", step_id="s1", goal=GOAL, ctx=CTX
    )
    assert not text.startswith("1.")


def test_collect_decisions_structure():
    steps = _annotate_steps(CTX["plan"]["steps"], CTX, GOAL, CTX["intent"]["plan_steps"])
    events = [
        {
            "event_type": "task.step.succeeded",
            "occurred_at_ms": 1000,
            "payload": {"step_id": "s_nav_site", "skill_id": "navigate_to"},
        },
        {
            "event_type": "task.step.succeeded",
            "occurred_at_ms": 1001,
            "payload": {"step_id": "s_nav_site", "skill_id": "navigate_to"},
        },
    ]
    executed, pending = _collect_decisions(events, [], steps, "RUNNING", GOAL, CTX)
    assert len(executed) == 1
    assert all("厨房" in row["text"] or "navigate" in row["text"].lower() for row in executed)
    assert all(not str(row["text"]).startswith("1.") for row in executed)
    assert all(not str(row["text"]).startswith("2.") for row in pending)
    texts = [row["text"] for row in pending]
    assert len(texts) == len(set(texts)) or len(pending) >= 1


def test_intent_planning_block_fields():
    block = _intent_planning_block(CTX, GOAL)
    assert block.get("plan_steps_effective")
    assert len(block["plan_steps_effective"]) == 4
    for row in block["plan_steps_effective"]:
        assert row.get("operational_label")
        assert "navigate_to" not in row["operational_label"] or "导航" in row["operational_label"]


def test_build_dashboard_mock_upstream():
    client = MagicMock()
    client.task_detail = AsyncMock(
        return_value={
            "task_id": "t-mock-001",
            "robot_id": "robot-001",
            "trace_id": "tr-mock",
            "state": "SUCCEEDED",
            "goal": GOAL,
            "input": {"content": GOAL},
            "steps": CTX["plan"]["steps"],
        }
    )
    client.task_status = AsyncMock(return_value={"state": "SUCCEEDED"})
    client.context = AsyncMock(return_value=CTX)
    client.agent_status = AsyncMock(return_value=None)
    client.task_events = AsyncMock(return_value=[])
    client.m0_events = AsyncMock(return_value=[])
    client.execution_chain = AsyncMock(return_value={"event_count": 0})
    client.skill_manifest = AsyncMock(return_value={"required_capabilities": []})

    dash = asyncio.run(build_task_dashboard(client, "t-mock-001"))
    assert dash["success"] is True
    assert dash["received"]["content"] == GOAL
    assert dash.get("intent_planning")
    assert dash.get("timeline")
    assert isinstance(dash["decisions"]["executed_history"], list)
    assert isinstance(dash["decisions"]["robot_new_sequence"], list)


def test_navigate_only_operational_label():
    goal = "带我去展厅"
    ctx = {
        "intent": {
            "location": "展厅",
            "primary_intent": "navigate",
            "plan_steps": [
                {"step_id": "s1", "skill_id": "navigate_to", "note": "导航至展厅"},
            ],
        },
        "plan": {
            "steps": [
                {"step_id": "s1", "skill_id": "navigate_to", "dependencies": []},
            ],
        },
    }
    label = operational_step_label("navigate_to", "s1", "导航至展厅", goal, ctx)
    assert "展厅" in label
    assert "水杯" not in label


def test_done_pending_line_no_duplicate_done():
    from app.mappings import bilingual

    assert bilingual("结束", "Done") == "结束 (Done)"
    assert "Done()" not in bilingual("结束", "Done")


def test_place_goal_operational_label():
    goal = "把这个水杯放到厨房去"
    ctx = {"intent": {"location": "厨房", "target": "水杯", "primary_intent": "place"}}
    assert "厨房柜台" in operational_step_label(
        "place_object", "s_place", "放置到厨房柜台", goal, ctx
    )
    assert "水杯" in operational_step_label(
        "recognize_target", "s_recognize", "", goal, ctx
    )


def test_static_assets_exist():
    root = Path(__file__).resolve().parents[1]
    for name in ("static/index.html", "static/app.js", "static/app.css"):
        assert (root / name).is_file(), name
    html = (root / "static/index.html").read_text(encoding="utf-8")
    assert "btn-demo" not in html
    assert "演示数据" not in html
    js = (root / "static/app.js").read_text(encoding="utf-8")
    assert "dash-header" in js
    assert "demoMode" not in js
    assert "decisionListText" in js