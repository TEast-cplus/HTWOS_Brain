from __future__ import annotations

import re

SKILL_LABEL_ZH: dict[str, str] = {
    "observe_scene": "观察场景",
    "navigate_to": "导航至目标",
    "grasp_object": "抓取物体",
    "recognize_target": "识别目标",
    "place_object": "放置物体",
}

CAPABILITY_LABEL_ZH: dict[str, str] = {
    "vision.object_detection": "物体检测",
    "vision.target_recognition": "目标识别",
    "manipulation.plan_grasp": "抓取规划",
    "manipulation.plan_place": "放置规划",
    "motion.execute_trajectory": "轨迹执行",
    "navigation.goto": "导航执行",
    "localization.get_pose": "位姿查询",
    "gripper.set": "夹爪控制",
    "policy.vla_infer": "VLA 策略推理",
    "cognition.vlm_infer": "VLM 推理",
}

EVENT_TYPE_ZH: dict[str, str] = {
    "task.created": "任务已创建",
    "task.started": "任务开始执行",
    "task.completed": "任务完成",
    "task.failed": "任务失败",
    "task.step.started": "步骤开始",
    "task.step.succeeded": "步骤成功",
    "task.step.failed": "步骤失败",
    "agent.plan.ready": "规划就绪",
    "skill.accepted": "技能已接纳",
    "skill.started": "技能开始",
    "skill.completed": "技能完成",
    "skill.capability.invoked": "技能调用能力",
    "capability.invoke.started": "能力调用开始",
    "capability.invoke.completed": "能力调用完成",
    "provider.invoke.completed": "Provider 调用完成",
    "provider.invoke.failed": "Provider 调用失败",
}

CAPABILITY_ACTION_EN: dict[str, str] = {
    "navigate": "Navigate_to",
    "motion.navigate": "Navigate_to",
    "perception.scan": "Scan",
    "manipulation.place": "Place",
    "manipulation.turn": "Turn",
    "manipulation.grasp": "Grasp",
    "navigation.goto": "Navigate_to",
    "manipulation.plan_grasp": "Plan_grasp",
    "manipulation.plan_place": "Plan_place",
    "gripper.set": "Gripper_set",
}


def bilingual(zh: str, en: str) -> str:
    en = (en or "").strip()
    zh = (zh or "").strip()
    if not en:
        return zh
    if not zh or zh == en:
        return en
    return f"{zh} ({en})"


def skill_display_name(skill_id: str, skill_name: str | None = None) -> str:
    if skill_name:
        return skill_name
    return SKILL_LABEL_ZH.get(skill_id, skill_id)


def skill_label_bilingual(skill_id: str, skill_name: str | None = None) -> str:
    zh = skill_display_name(skill_id, skill_name)
    return bilingual(zh, skill_id)


def capability_label_bilingual(capability_id: str) -> str:
    zh = CAPABILITY_LABEL_ZH.get(capability_id, capability_id.replace(".", " "))
    return bilingual(zh, capability_id)


def event_type_bilingual(event_type: str) -> str:
    et = event_type or ""
    zh = EVENT_TYPE_ZH.get(et, et.replace(".", " ").replace("_", " "))
    return bilingual(zh, et)


def format_decision_line(index: int, text: str) -> str:
    return f"{index}. {text}"


def _intent_blob(ctx: dict | None) -> dict:
    if not ctx or not isinstance(ctx.get("intent"), dict):
        return {}
    return ctx["intent"]


def extract_goal_entities(goal: str, ctx: dict | None = None) -> tuple[str, str]:
    """从 Context intent 与用户 goal 抽取 target、location。"""
    intent = _intent_blob(ctx)
    parsed = intent.get("parsed") if isinstance(intent.get("parsed"), dict) else {}
    target = str(intent.get("target") or parsed.get("target") or "").strip()
    location = str(intent.get("location") or parsed.get("location") or "").strip()
    g = goal or ""
    if not target:
        if "水杯" in g:
            target = "水杯"
        elif "杯" in g:
            target = "杯子"
        elif "瓶" in g:
            target = "瓶子"
    if not location:
        if "厨房" in g:
            location = "厨房"
        elif "展厅" in g:
            location = "展厅"
        elif "客厅" in g:
            location = "客厅"
        elif "卧室" in g:
            location = "卧室"
    return target, location


def _is_return_navigate_step(step_id: str) -> bool:
    sid = (step_id or "").lower()
    return "return" in sid or "user" in sid or sid == "s_nav_return"


def _refine_step_note(
    note: str, skill_id: str, step_id: str, target: str, location: str
) -> str:
    n = (note or "").strip()
    generic_nav = ("导航至目标区域", "导航至目标", "导航到目标", "前往目标")
    if skill_id == "navigate_to" and n in generic_nav:
        if _is_return_navigate_step(step_id):
            return "导航至用户位置"
        if location:
            return f"导航至{location}"
    if skill_id == "recognize_target" and n in ("识别目标物体", "识别目标", ""):
        if target:
            return f"识别{target}"
    if skill_id == "grasp_object" and n in ("抓取目标物体", "抓取物体", ""):
        if target:
            return f"抓取{target}"
    return n


def operational_step_label(
    skill_id: str,
    step_id: str = "",
    note: str = "",
    goal: str = "",
    ctx: dict | None = None,
) -> str:
    """具体操作文案：导航至厨房、抓取水杯等（非技能代称）。"""
    if not skill_id:
        return "—"
    target, location = extract_goal_entities(goal, ctx)
    note = _refine_step_note(note, skill_id, step_id, target, location)

    if note:
        if skill_id == "navigate_to":
            loc = note.replace("导航至", "").replace("导航到", "").strip() or "目标"
            return bilingual(note, f"Navigate_to({loc})")
        if skill_id == "recognize_target":
            obj = note.replace("识别", "").strip() or target or "目标"
            return bilingual(note, f"Recognize({obj})")
        if skill_id == "grasp_object":
            obj = note.replace("抓取", "").strip() or target or "物体"
            return bilingual(note, f"Grasp({obj})")
        if skill_id == "place_object":
            return bilingual(note, "Place()")

    if skill_id == "navigate_to":
        if _is_return_navigate_step(step_id):
            return bilingual("导航至用户位置", "Navigate_to(user)")
        loc = location or "目标区域"
        return bilingual(f"导航至{loc}", f"Navigate_to({loc})")
    if skill_id == "recognize_target":
        obj = target or "目标物体"
        return bilingual(f"识别{obj}", f"Recognize({obj})")
    if skill_id == "grasp_object":
        obj = target or "物体"
        return bilingual(f"抓取{obj}", f"Grasp({obj})")
    if skill_id == "place_object":
        obj = target or "物体"
        g = goal or ""
        if "厨房" in g or location == "厨房":
            surf = "厨房柜台" if "柜台" not in note else note.replace("放置到", "")
            if note and "放置" in note:
                return bilingual(note, f"Place({obj},{surf})")
            return bilingual(f"放置{obj}到厨房柜台", f"Place({obj},kitchen_counter)")
        loc = location or "目标位置"
        if note and "放置" in note:
            return bilingual(note, f"Place({obj},{loc})")
        return bilingual(f"将{obj}放到{loc}", f"Place({obj},{loc})")
    if skill_id == "observe_scene":
        return bilingual("观察场景", "Scan(scene)")
    return skill_label_bilingual(skill_id)


def decision_from_skill(
    skill_id: str,
    note: str = "",
    *,
    step_id: str = "",
    goal: str = "",
    ctx: dict | None = None,
) -> str:
    return operational_step_label(skill_id, step_id, note, goal, ctx)


def capability_to_decision(capability_id: str, payload: dict) -> str:
    en = CAPABILITY_ACTION_EN.get(
        capability_id, capability_id.replace(".", "_")
    )
    target = payload.get("target") or payload.get("location") or payload.get("room")
    if not target and payload.get("input"):
        inp = payload["input"]
        if isinstance(inp, dict):
            target = inp.get("target") or inp.get("location")
    en_line = en
    if target:
        obj = payload.get("object") or payload.get("target_object") or ""
        if en in ("Place", "Plan_place") and obj:
            en_line = f"{en}({obj},{target})"
        elif en == "Turn":
            state = payload.get("state") or target
            en_line = f"{en}({obj or '旋钮'},{state})"
        else:
            en_line = f"{en}({target})"
    zh = CAPABILITY_LABEL_ZH.get(capability_id, "调用能力")
    if target:
        zh = f"{zh} @ {target}"
    return bilingual(zh, en_line)


def parse_skill_unavailable(detail: str) -> str | None:
    if not detail:
        return None
    m = re.search(r"技能不可用:\s*(\S+)", detail)
    if m:
        return m.group(1)
    if "place_object" in detail:
        return "place_object"
    return None


def failure_code_bilingual(code: str) -> str:
    codes = {
        "E-TASK-0502": "规划阶段失败 (E-TASK-0502)",
        "E-TASK-0501": "无法连接规划服务 (E-TASK-0501)",
        "E-TASK-0505": "规划步骤为空 (E-TASK-0505)",
    }
    return codes.get(code, code)