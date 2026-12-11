from __future__ import annotations

import json
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

from app.mappings import (
    bilingual,
    capability_label_bilingual,
    capability_to_decision,
    decision_from_skill,
    event_type_bilingual,
    extract_goal_entities,
    failure_code_bilingual,
    operational_step_label,
    parse_skill_unavailable,
    skill_display_name,
    skill_label_bilingual,
)
from app.upstream import UpstreamClient


def _ms_to_clock(ms: int, origin_ms: int) -> str:
    delta = max(0, ms - origin_ms) // 1000
    m, s = divmod(delta, 60)
    return f"{m}:{s:02d}"


def _parse_created_ms(task: dict[str, Any]) -> int:
    created = task.get("created_at")
    if isinstance(created, dict) and "unix_ms" in created:
        return int(created["unix_ms"])
    if isinstance(created, (int, float)):
        return int(created)
    return 0


def _plan_steps_from_context(ctx: dict[str, Any] | None) -> list[dict[str, Any]]:
    if not ctx:
        return []
    intent = ctx.get("intent") or {}
    if isinstance(intent, dict):
        steps = intent.get("plan_steps")
        if isinstance(steps, list) and steps:
            return steps
        model_out = intent.get("model_output") or {}
        if isinstance(model_out, dict):
            steps = model_out.get("plan_steps")
            if isinstance(steps, list):
                return steps
    steps = ctx.get("plan_steps")
    if isinstance(steps, list):
        return steps
    return []


def _task_graph_steps(ctx: dict[str, Any] | None, task: dict[str, Any]) -> list[dict[str, Any]]:
    if ctx and isinstance(ctx.get("plan"), dict):
        tg = ctx["plan"]
        if isinstance(tg.get("steps"), list) and tg["steps"]:
            return tg["steps"]
    if ctx and isinstance(ctx.get("task_graph"), dict):
        tg = ctx["task_graph"]
        if isinstance(tg.get("steps"), list) and tg["steps"]:
            return tg["steps"]
        nodes = tg.get("nodes")
        if isinstance(nodes, list):
            return [
                {
                    "step_id": n.get("node_id"),
                    "skill_id": n.get("skill_id"),
                    "dependencies": n.get("depends_on_node_ids") or [],
                }
                for n in nodes
                if isinstance(n, dict)
            ]
    return list(task.get("steps") or [])


def _annotate_steps(
    steps: list[dict[str, Any]],
    ctx: dict[str, Any] | None,
    goal: str,
    plan_steps_llm: list[dict[str, Any]] | None = None,
) -> list[dict[str, Any]]:
    note_by_id: dict[str, str] = {}
    for ps in plan_steps_llm or []:
        if isinstance(ps, dict) and ps.get("step_id"):
            note_by_id[str(ps["step_id"])] = str(
                ps.get("note") or ps.get("label") or ps.get("description") or ""
            )
    annotated: list[dict[str, Any]] = []
    for raw in steps:
        s = dict(raw)
        sid = str(s.get("step_id") or "")
        s["note"] = str(s.get("note") or note_by_id.get(sid, ""))
        s["operational_label"] = operational_step_label(
            str(s.get("skill_id") or ""),
            sid,
            s["note"],
            goal,
            ctx,
        )
        annotated.append(s)
    return annotated


def _step_intervals(
    steps: list[dict[str, Any]],
    events: list[dict[str, Any]],
    origin_ms: int,
    goal: str = "",
    ctx: dict[str, Any] | None = None,
) -> list[dict[str, Any]]:
    by_step: dict[str, dict[str, int]] = {}
    for ev in events:
        et = ev.get("event_type") or ""
        payload = ev.get("payload") or {}
        if not isinstance(payload, dict):
            payload = {}
        step_id = payload.get("step_id") or ""
        t = int(ev.get("occurred_at_ms") or 0)
        if not step_id:
            continue
        row = by_step.setdefault(step_id, {})
        if et == "task.step.started":
            row["start"] = t
        elif et == "task.step.failed":
            row["end"] = t
            row["failed"] = True
            if payload.get("error_detail"):
                row["error_detail"] = payload.get("error_detail")
            if payload.get("error_code"):
                row["error_code"] = payload.get("error_code")
        elif et == "task.step.succeeded":
            row["end"] = t

    timeline: list[dict[str, Any]] = []
    for i, step in enumerate(steps, start=1):
        sid = step.get("step_id") or f"step-{i}"
        skill_id = step.get("skill_id") or ""
        sid_key = str(step.get("step_id") or sid)
        label = step.get("operational_label")
        if not label and skill_id:
            label = operational_step_label(
                str(skill_id),
                sid_key,
                str(step.get("note") or step.get("label") or ""),
                goal,
                ctx,
            )
        if not label:
            label = "—"
        interval = by_step.get(sid, {})
        start_ms = interval.get("start") or origin_ms
        end_ms = interval.get("end") or start_ms
        if end_ms < start_ms:
            end_ms = start_ms
        time_range = f"{_ms_to_clock(start_ms, origin_ms)}–{_ms_to_clock(end_ms, origin_ms)}"
        if interval.get("failed"):
            status = "failed"
        else:
            status = "done" if "end" in interval else (
                "running" if "start" in interval else "pending"
            )
        status_label = {
            "done": "已完成 (done)",
            "running": "执行中 (running)",
            "pending": "待执行 (pending)",
            "failed": "失败 (failed)",
        }.get(status, status)
        row = {
            "order": f"{i:02d}",
            "time_range": time_range,
            "title": label,
            "step_id": sid,
            "skill_id": skill_id,
            "status": status,
            "status_label": status_label,
        }
        if interval.get("error_code"):
            row["error_code"] = interval["error_code"]
        if interval.get("error_detail"):
            row["error_detail"] = interval["error_detail"]
        timeline.append(row)
    return timeline


def _compute_progress(timeline: list[dict[str, Any]], state: str) -> float:
    if not timeline:
        if state in ("SUCCEEDED", "COMPLETED"):
            return 1.0
        if state in ("FAILED", "REJECTED", "CANCELLED"):
            return 0.0
        return 0.0
    done = sum(1 for t in timeline if t.get("status") == "done")
    running = sum(1 for t in timeline if t.get("status") == "running")
    frac = (done + 0.35 * running) / len(timeline)
    if state in ("SUCCEEDED", "COMPLETED"):
        return 1.0
    if state in ("FAILED", "REJECTED"):
        return round(frac, 3)
    return min(0.99, round(frac, 3))


def _collect_decisions(
    m0_events: list[dict[str, Any]],
    task_events: list[dict[str, Any]],
    steps: list[dict[str, Any]],
    state: str,
    goal: str = "",
    ctx: dict[str, Any] | None = None,
) -> tuple[list[dict[str, Any]], list[dict[str, Any]]]:
    executed: list[str] = []
    seen_step: set[str] = set()
    seen_event: set[tuple[str, str]] = set()
    step_by_id: dict[str, dict[str, Any]] = {
        str(s.get("step_id") or ""): s for s in steps if s.get("step_id")
    }

    def push_step(step_id: str, skill_id: str, note: str = "") -> None:
        key = step_id or skill_id
        if not key or key in seen_step:
            return
        seen_step.add(key)
        meta = step_by_id.get(step_id, {})
        if not note:
            note = str(meta.get("note") or meta.get("label") or "")
        line = meta.get("operational_label") or decision_from_skill(
            skill_id, note, step_id=step_id, goal=goal, ctx=ctx
        )
        executed.append(line)

    all_events = sorted(
        m0_events + task_events,
        key=lambda e: int(e.get("occurred_at_ms") or e.get("sequence") or 0),
    )
    for ev in all_events:
        et = ev.get("event_type") or ""
        payload = ev.get("payload") if isinstance(ev.get("payload"), dict) else {}
        if et in ("task.step.succeeded", "task.step.failed"):
            step_id = str(payload.get("step_id") or "")
            dedupe_key = (et, step_id or str(payload.get("skill_id") or ""))
            if dedupe_key in seen_event:
                continue
            seen_event.add(dedupe_key)
        if et == "task.step.succeeded":
            step_id = str(payload.get("step_id") or "")
            sn = str(payload.get("skill_id") or payload.get("skill_name") or "step")
            push_step(step_id, sn)
        elif et == "task.failed":
            code = payload.get("failure_code") or ""
            detail = payload.get("failure_detail") or ""
            fail_line = bilingual(
                f"任务失败 {failure_code_bilingual(code)}",
                detail or code or "task.failed",
            )
            if fail_line not in executed:
                executed.append(fail_line)
        elif et.startswith("capability.invoke.") and "started" in et:
            cap = payload.get("capability_id") or "Capability"
            cap_line = capability_to_decision(cap, payload)
            if cap_line not in executed:
                executed.append(cap_line)
        elif et == "skill.capability.invoked":
            cap = payload.get("capability_id") or "Invoke"
            cap_line = capability_to_decision(cap, payload)
            if cap_line not in executed:
                executed.append(cap_line)

    executed_rows = [{"index": i + 1, "text": t} for i, t in enumerate(executed)]

    completed_steps: set[str] = set(seen_step)

    pending_skills: list[str] = []
    pending_seen: set[str] = set()
    for step in steps:
        sid = str(step.get("step_id") or "")
        if sid and sid in completed_steps:
            continue
        skill_id = str(step.get("skill_id") or "")
        if not skill_id:
            continue
        note = str(step.get("note") or step.get("label") or "")
        line = step.get("operational_label") or decision_from_skill(
            skill_id, note, step_id=sid, goal=goal, ctx=ctx
        )
        dedupe = sid or skill_id
        if dedupe in pending_seen:
            continue
        pending_seen.add(dedupe)
        pending_skills.append(line)

    done_line = bilingual("结束", "Done")
    if state in ("SUCCEEDED", "COMPLETED"):
        pending_skills = [done_line]
    elif pending_skills:
        pending_skills = [x for x in pending_skills if x != done_line]

    start_idx = len(executed_rows) + 1
    pending_rows = [
        {"index": start_idx + i, "text": t} for i, t in enumerate(pending_skills)
    ]
    return executed_rows, pending_rows


def _enrich_failure_summary(
    task: dict[str, Any], m0_events: list[dict[str, Any]]
) -> dict[str, Any] | None:
    failure = task.get("failure")
    if not failure or not isinstance(failure, dict):
        for ev in reversed(m0_events):
            if ev.get("event_type") != "task.failed":
                continue
            p = ev.get("payload") if isinstance(ev.get("payload"), dict) else {}
            failure = {
                "code": p.get("failure_code"),
                "detail": p.get("failure_detail"),
                "domain": "TASK",
            }
            break
    if not failure:
        return None
    code = failure.get("code") or ""
    detail = failure.get("detail") or ""
    skill = task.get("failed_skill_id") or parse_skill_unavailable(detail)
    if not skill and ";" in detail:
        skill = parse_skill_unavailable(detail.split(";", 1)[-1])
    phase = "PLAN" if code in ("E-TASK-0502", "E-TASK-0501", "E-TASK-0505") else "RUN"
    return {
        "code": code,
        "code_label": failure_code_bilingual(code) if code else "",
        "detail": detail,
        "detail_label": bilingual(detail, detail) if detail else "",
        "failed_step_id": task.get("failed_step_id"),
        "failed_skill_id": skill,
        "failed_skill_label": skill_label_bilingual(skill) if skill else None,
        "domain": failure.get("domain"),
        "phase": phase,
        "phase_label": bilingual(
            "规划阶段" if phase == "PLAN" else "执行阶段", phase
        ),
    }


def _planning_failure_timeline(
    timeline: list[dict[str, Any]],
    steps: list[dict[str, Any]],
    failure_summary: dict[str, Any] | None,
    origin_ms: int,
    ctx: dict[str, Any] | None,
    goal: str = "",
) -> list[dict[str, Any]]:
    if timeline:
        return timeline
    if not failure_summary or failure_summary.get("phase") != "PLAN":
        return timeline
    plan_intent = (ctx or {}).get("intent") or {}
    if not steps and isinstance(plan_intent, dict):
        ps = plan_intent.get("plan_steps") or []
        parsed = plan_intent.get("parsed") or {}
        if isinstance(parsed, dict) and parsed.get("plan_steps"):
            ps = parsed["plan_steps"]
        for i, row in enumerate(ps, start=1):
            if not isinstance(row, dict):
                continue
            sid = row.get("skill_id") or ""
            steps.append(
                {
                    "step_id": row.get("step_id") or f"plan-{i}",
                    "skill_id": sid,
                    "note": row.get("note", ""),
                }
            )
    out: list[dict[str, Any]] = [
        {
            "order": "01",
            "time_range": "0:00–0:04",
            "title": bilingual("意图理解（LLM）", "IntentUnderstanding"),
            "step_id": "phase-intent",
            "skill_id": "intent.llm.v1",
            "status": "done",
            "status_label": "已完成 (done)",
        },
        {
            "order": "02",
            "time_range": "0:04–0:05",
            "title": bilingual("生成任务图", "GeneratePlan"),
            "step_id": "phase-plan",
            "skill_id": "planner",
            "status": "done",
            "status_label": "已完成 (done)",
        },
    ]
    failed_skill = failure_summary.get("failed_skill_id")
    for i, step in enumerate(steps, start=3):
        sid = step.get("skill_id") or ""
        step_id = str(step.get("step_id") or f"plan-{i}")
        is_fail = failed_skill and sid == failed_skill
        title = step.get("operational_label") or operational_step_label(
            str(sid),
            step_id,
            str(step.get("note") or ""),
            goal,
            ctx,
        )
        out.append(
            {
                "order": f"{i:02d}",
                "time_range": "—",
                "title": title,
                "step_id": step_id,
                "skill_id": sid,
                "status": "failed" if is_fail else "pending",
                "status_label": "失败 (failed)" if is_fail else "未执行 (skipped)",
                "error_code": failure_summary.get("code") if is_fail else None,
                "error_detail": failure_summary.get("detail") if is_fail else None,
            }
        )
    if not steps and failed_skill:
        out.append(
            {
                "order": "03",
                "time_range": "—",
                "title": skill_label_bilingual(failed_skill),
                "step_id": "validate-fail",
                "skill_id": failed_skill,
                "status": "failed",
                "status_label": "失败 (failed)",
                "error_code": failure_summary.get("code"),
                "error_detail": failure_summary.get("detail"),
            }
        )
    out.append(
        {
            "order": f"{len(out) + 1:02d}",
            "time_range": "—",
            "title": bilingual("技能注册校验", "ValidatePlanSkills"),
            "step_id": "phase-validate",
            "skill_id": "skill_registry",
            "status": "failed",
            "status_label": "失败 (failed)",
            "error_code": failure_summary.get("code"),
            "error_detail": failure_summary.get("detail"),
        }
    )
    return out


def _intent_planning_block(
    ctx: dict[str, Any] | None, content: str
) -> dict[str, Any]:
    intent: dict[str, Any] = {}
    if ctx and isinstance(ctx.get("intent"), dict):
        intent = ctx["intent"]
    parsed = intent.get("parsed") if isinstance(intent.get("parsed"), dict) else {}
    model_out = (
        intent.get("model_output")
        if isinstance(intent.get("model_output"), dict)
        else {}
    )
    plan_steps = (
        intent.get("plan_steps")
        or parsed.get("plan_steps")
        or model_out.get("plan_steps")
        or []
    )
    if not isinstance(plan_steps, list):
        plan_steps = []

    target, location = extract_goal_entities(content, ctx)
    plan_rows: list[dict[str, Any]] = []
    for i, row in enumerate(plan_steps, start=1):
        if not isinstance(row, dict):
            continue
        sid = str(row.get("skill_id") or "")
        step_id = str(row.get("step_id") or f"llm-{i}")
        note = str(
            row.get("note") or row.get("label") or row.get("description") or ""
        )
        plan_rows.append(
            {
                "index": i,
                "step_id": step_id,
                "skill_id": sid,
                "skill_label": skill_label_bilingual(sid) if sid else "—",
                "operational_label": operational_step_label(
                    sid, step_id, note, content, ctx
                ),
                "note": note,
                "dependencies": row.get("dependencies") or [],
            }
        )

    task_graph_meta: dict[str, Any] = {}
    effective_steps: list[dict[str, Any]] = []
    if ctx:
        plan_blob = ctx.get("plan")
        if not isinstance(plan_blob, dict):
            plan_blob = ctx.get("task_graph")
        if isinstance(plan_blob, dict):
            raw_steps = plan_blob.get("steps") or []
            if isinstance(raw_steps, list):
                for i, row in enumerate(raw_steps, start=1):
                    if not isinstance(row, dict):
                        continue
                    sid = str(row.get("skill_id") or "")
                    step_id = str(row.get("step_id") or f"g-{i}")
                    note = str(row.get("note") or "")
                    effective_steps.append(
                        {
                            "index": i,
                            "step_id": step_id,
                            "skill_id": sid,
                            "skill_label": skill_label_bilingual(sid) if sid else "—",
                            "operational_label": operational_step_label(
                                sid, step_id, note, content, ctx
                            ),
                            "dependencies": row.get("dependencies") or [],
                        }
                    )
            task_graph_meta = {
                "graph_id": plan_blob.get("graph_id"),
                "graph_revision": plan_blob.get("graph_revision"),
                "planner_version": plan_blob.get("planner_version"),
                "rationale": plan_blob.get("rationale"),
                "steps": raw_steps if isinstance(raw_steps, list) else [],
            }

    llm_used = bool(intent.get("success")) and not intent.get("fallback", True)
    raw_parsed = parsed if parsed else model_out
    return {
        "user_goal": content,
        "semantic_goal": intent.get("semantic_goal") or content,
        "engine": intent.get("engine"),
        "llm_used": llm_used,
        "fallback": intent.get("fallback", True),
        "confidence": intent.get("confidence"),
        "target": intent.get("target") or parsed.get("target") or target,
        "location": intent.get("location") or parsed.get("location") or location,
        "primary_intent": parsed.get("primary_intent") or intent.get("primary_intent"),
        "intent_tags": intent.get("intent_tags"),
        "plan_steps_llm": plan_rows,
        "plan_steps_effective": effective_steps,
        "parsed_json": raw_parsed,
        "replan": intent.get("replan", False),
        "replan_reason": intent.get("replan_reason"),
        "replan_count": intent.get("replan_count"),
        "task_graph": task_graph_meta,
    }


async def _skill_composition(
    client: UpstreamClient, steps: list[dict[str, Any]]
) -> list[dict[str, Any]]:
    bindings: list[dict[str, Any]] = []
    seen: set[str] = set()
    for step in steps:
        sid = str(step.get("skill_id") or "")
        if not sid or sid in seen:
            continue
        seen.add(sid)
        manifest = await client.skill_manifest(sid)
        caps: list[dict[str, Any]] = []
        if manifest:
            for cap in manifest.get("required_capabilities") or []:
                if not isinstance(cap, dict):
                    continue
                cid = str(cap.get("capability_id") or "")
                caps.append(
                    {
                        "capability_id": cid,
                        "label": capability_label_bilingual(cid),
                        "optional": bool(cap.get("optional", False)),
                    }
                )
        bindings.append(
            {
                "skill_id": sid,
                "skill_label": skill_label_bilingual(sid),
                "display_name": manifest.get("display_name") if manifest else None,
                "description": manifest.get("description") if manifest else None,
                "capabilities": caps,
                "manifest_found": manifest is not None,
            }
        )
    return bindings


def load_demo_dashboard(path: Path) -> dict[str, Any] | None:
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError):
        return None


async def build_task_dashboard(
    client: UpstreamClient, task_id: str, demo_path: Path | None = None
) -> dict[str, Any]:
    if task_id == "demo" or task_id.startswith("demo-"):
        if demo_path:
            demo = load_demo_dashboard(demo_path)
            if demo:
                return demo

    task = await client.task_detail(task_id)
    if not task:
        return {"success": False, "error": "TASK_NOT_FOUND", "task_id": task_id}

    status = await client.task_status(task_id)
    ctx = await client.context(task_id)
    agent = await client.agent_status(task_id)
    trace_id = task.get("trace_id") or ""
    task_events = await client.task_events(task_id)
    m0_events = await client.m0_events(task_id=task_id, trace_id=trace_id or None)
    chain = await client.execution_chain(trace_id) if trace_id else {}

    content = task.get("goal") or (task.get("input") or {}).get("content") or ""
    state = task.get("state") or (status or {}).get("state") or ""
    steps = _task_graph_steps(ctx, task)
    if not steps and agent and isinstance(agent.get("task_graph"), dict):
        steps = agent["task_graph"].get("steps") or []
    step_states: dict[str, dict[str, Any]] = {}
    if isinstance(task.get("steps"), list):
        for st in task["steps"]:
            if isinstance(st, dict) and st.get("step_id"):
                step_states[st["step_id"]] = st

    origin_ms = _parse_created_ms(task)
    if not origin_ms and m0_events:
        origin_ms = min(int(e.get("occurred_at_ms") or 0) for e in m0_events if e.get("occurred_at_ms"))

    plan_steps_llm = _plan_steps_from_context(ctx)
    if not steps and plan_steps_llm:
        for i, ps in enumerate(plan_steps_llm, start=1):
            if not isinstance(ps, dict):
                continue
            steps.append(
                {
                    "step_id": ps.get("step_id") or f"plan-{i}",
                    "skill_id": ps.get("skill_id") or "",
                    "label": ps.get("label") or ps.get("description") or ps.get("title"),
                    "dependencies": ps.get("dependencies") or [],
                }
            )

    steps = _annotate_steps(steps, ctx, content, plan_steps_llm)

    intent_planning = _intent_planning_block(ctx, content)
    skill_composition = await _skill_composition(client, steps)

    timeline = _step_intervals(
        steps, m0_events + task_events, origin_ms, content, ctx
    )
    failure_summary = _enrich_failure_summary(task, m0_events)
    for row in timeline:
        sid = row.get("step_id")
        if sid and sid in step_states:
            st = step_states[sid]
            if st.get("state") == "FAILED":
                row["status"] = "failed"
            if st.get("failure") and isinstance(st["failure"], dict):
                row["error_code"] = st["failure"].get("code")
                row["error_detail"] = st["failure"].get("detail")
    timeline = _planning_failure_timeline(
        timeline, steps, failure_summary, origin_ms, ctx, content
    )
    progress = _compute_progress(timeline, state)
    executed, pending = _collect_decisions(
        m0_events, task_events, steps, state, content, ctx
    )
    if failure_summary and failure_summary.get("phase") == "PLAN":
        if not executed:
            executed.append(
                {
                    "index": 1,
                    "text": bilingual(
                        "意图理解（LLM）", "IntentUnderstanding (qwen3)"
                    ),
                }
            )
        failed_skill = failure_summary.get("failed_skill_id")
        if failed_skill:
            idx = len(executed) + 1
            executed.append(
                {
                    "index": idx,
                    "text": bilingual(
                        f"规划校验失败：{skill_label_bilingual(failed_skill)}",
                        f"ValidatePlanSkills failed: {failed_skill}",
                    ),
                }
            )
        plan_pending: list[str] = []
        plan_seen: set[str] = set()
        for s in steps:
            sid = str(s.get("skill_id") or "")
            if not sid:
                continue
            step_id = str(s.get("step_id") or sid)
            if step_id in plan_seen:
                continue
            plan_seen.add(step_id)
            plan_pending.append(
                operational_step_label(sid, step_id, "", content, ctx)
            )
        pending = [
            {"index": len(executed) + i + 1, "text": line}
            for i, line in enumerate(plan_pending)
        ]

    combined_events = sorted(
        m0_events + task_events,
        key=lambda e: int(e.get("occurred_at_ms") or e.get("sequence") or 0),
    )
    event_rows: list[dict[str, Any]] = []
    for ev in combined_events[-80:]:
        payload = ev.get("payload") if isinstance(ev.get("payload"), dict) else {}
        et = ev.get("event_type") or ev.get("type") or ""
        cap = payload.get("capability_id")
        skill = payload.get("skill_id") or payload.get("skill_name")
        detail_parts: list[str] = []
        if payload.get("failure_code"):
            detail_parts.append(
                bilingual(
                    f"错误 {payload.get('failure_code')}",
                    str(payload.get("failure_code")),
                )
            )
        if payload.get("failure_detail"):
            detail_parts.append(str(payload.get("failure_detail")))
        if cap:
            detail_parts.append(capability_label_bilingual(str(cap)))
        elif skill:
            detail_parts.append(skill_label_bilingual(str(skill)))
        elif payload.get("step_id"):
            detail_parts.append(str(payload.get("step_id")))
        elif payload.get("goal"):
            detail_parts.append(str(payload.get("goal"))[:80])
        detail = " · ".join(detail_parts)
        src = ev.get("source_module") or ev.get("source") or ""
        event_rows.append(
            {
                "occurred_at_ms": ev.get("occurred_at_ms"),
                "event_type": et,
                "event_type_label": event_type_bilingual(et),
                "source": src,
                "source_label": bilingual("来源模块", src) if src else "—",
                "detail": detail or "—",
            }
        )

    return {
        "success": True,
        "task_id": task_id,
        "robot_id": task.get("robot_id"),
        "trace_id": trace_id,
        "state": state,
        "received": {"content": content, "type": (task.get("input") or {}).get("type", "text")},
        "intent_planning": intent_planning,
        "skill_composition": skill_composition,
        "progress": progress,
        "failure_summary": failure_summary,
        "timeline": timeline,
        "decisions": {
            "executed_history": executed,
            "robot_new_sequence": pending,
        },
        "event_log": event_rows,
        "sources": {
            "task": True,
            "context": ctx is not None,
            "agent": agent is not None,
            "m0_event_count": len(m0_events),
            "task_event_count": len(task_events),
        },
        "raw": {
            "task": task,
            "status": status,
            "context": ctx,
            "agent": agent,
            "execution_chain_summary": {
                "event_count": chain.get("event_count"),
                "observability": chain.get("observability"),
            },
        },
        "updated_at": datetime.now(timezone.utc).isoformat(),
    }