#!/usr/bin/env bash
# 按 task_id / trace_id 打印 M0 Event Bus 汇总与每条事件详情
set -euo pipefail

M0="${HTWOS_EVENT_BUS_URL:-http://127.0.0.1:8098}"
TASK_ID="${1:-}"
TRACE_ID="${2:-}"

usage() {
  cat <<'EOF'
用法:
  m0_events_detail.sh <task_id> [trace_id]
  m0_events_detail.sh --trace <trace_id>

示例:
  ./htwos.sh m0-events t-261209-d335c4 seq01-1796809553
  ./htwos.sh m0-events --trace seq01-1796809553
EOF
}

if [[ "${1:-}" == "--trace" ]]; then
  TRACE_ID="${2:-}"
  TASK_ID=""
fi

if [[ -z "$TASK_ID" && -z "$TRACE_ID" ]]; then
  usage >&2
  exit 2
fi

if [[ -n "$TRACE_ID" ]]; then
  echo "== M0 execution-chain trace_id=$TRACE_ID =="
  CHAIN=$(curl -sfS "$M0/v1/execution-chain?trace_id=$TRACE_ID&limit=500")
  echo "$CHAIN" | python3 -m json.tool
  echo ""
  echo "== 事件明细（按时序） =="
  echo "$CHAIN" | python3 <<'PY'
import json, sys
d = json.load(sys.stdin)
for i, ev in enumerate(d.get("events") or [], 1):
    et = ev.get("event_type", "?")
    src = ev.get("source_module", "?")
    ent = ev.get("entity_id", ev.get("entity_type", "?"))
    tid = ev.get("task_id", "")
    pay = ev.get("payload") or {}
    cap = pay.get("capability_id") or pay.get("skill_name") or ""
    prov = pay.get("provider_id") or ""
    step = pay.get("step_id") or ""
    skill = pay.get("skill_name") or pay.get("skill_id") or ""
    extra = []
    if step:
        extra.append(f"step={step}")
    if skill:
        extra.append(f"skill={skill}")
    if cap:
        extra.append(f"capability={cap}")
    if prov:
        extra.append(f"provider={prov}")
    goal = pay.get("goal") or pay.get("task_goal") or ""
    if goal:
        extra.append(f"goal={goal[:80]}")
    tail = " ".join(extra)
    print(f"  [{i:03d}] {et} | source={src} entity={ent} task={tid} {tail}")
    if pay:
        print(f"         payload={json.dumps(pay, ensure_ascii=False)[:280]}")
PY
  exit 0
fi

QS="task_id=$TASK_ID"
[[ -n "$TRACE_ID" ]] && QS="$QS&trace_id=$TRACE_ID"

echo "== M0 query ?$QS =="
EV=$(curl -sfS "$M0/v1/events?$QS&limit=500")
echo "$EV" | python3 -m json.tool

echo ""
echo "== 事件明细 =="
echo "$EV" | python3 <<'PY'
import json, sys
d = json.load(sys.stdin)
for i, ev in enumerate(d.get("events") or [], 1):
    print(f"  [{i:03d}] {ev.get('event_type')} seq={ev.get('sequence')} "
          f"trace={ev.get('trace_id')} payload={json.dumps(ev.get('payload') or {}, ensure_ascii=False)[:240]}")
PY