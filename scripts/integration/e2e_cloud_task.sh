#!/usr/bin/env bash
# 端到端：云端 Console 下发 → 网关 → 执行至 SUCCEEDED → 校验 dashboard 聚合
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
export HTWOS_BRAIN_ROOT="$REPO_ROOT"

GW="${HTWOS_GATEWAY_URL:-http://127.0.0.1:8080}"
TASK="${HTWOS_TASK_URL:-http://127.0.0.1:8089}"
CONSOLE="${HTWOS_CLOUD_CONSOLE_URL:-http://127.0.0.1:8200}"
TRACE="e2e-cloud-$(date +%s)"
GOAL="${E2E_GOAL:-导航到厨房拿水杯}"

need_health() {
  local url="$1" name="$2"
  if ! curl -sf --max-time 5 "$url" >/dev/null; then
    echo "FAIL: $name 未就绪 $url — 请先 ./htwos.sh start 与 ./htwos.sh cloud-console" >&2
    exit 1
  fi
}

fetch_task_json() {
  local task_id="$1"
  if curl -sfS --max-time 15 "$GW/v1/tasks/$task_id" 2>/dev/null; then
    return 0
  fi
  curl -sfS --max-time 15 "$TASK/v1/tasks/$task_id"
}

need_health "$GW/v1/health" "Gateway"
need_health "$CONSOLE/v1/health" "Cloud Console"

BODY_FILE="$(mktemp)"
DASH_FILE="$(mktemp)"
trap 'rm -f "$BODY_FILE" "$DASH_FILE"' EXIT

export E2E_TRACE="$TRACE" E2E_GOAL="$GOAL"
python3 - <<'PY' >"$BODY_FILE"
import json, os
print(json.dumps({
    "robot_id": "robot-001",
    "source": {
        "channel": "e2e",
        "application": "CLOUD_UI",
        "user_id": "e2e",
        "auth_scope": ["app.task.create"],
    },
    "input": {"type": "text", "content": os.environ["E2E_GOAL"], "locale": "zh-CN"},
    "constraints": {
        "deadline_ms": 120000,
        "max_retry": 1,
        "safety_profile": "normal",
        "allow_cloud": False,
    },
    "priority": 100,
    "idempotency_key": "e2e-" + os.environ["E2E_TRACE"],
}, ensure_ascii=False))
PY

echo "== POST Cloud Console → Gateway =="
CREATE=$(curl -sS -X POST "$CONSOLE/v1/monitor/tasks" \
  -H 'Content-Type: application/json' \
  -H "X-Trace-Id: $TRACE" \
  -d @"$BODY_FILE")
echo "$CREATE" | python3 -m json.tool
TASK_ID=$(echo "$CREATE" | python3 -c "import json,sys; print(json.load(sys.stdin)['task_id'])")
STATE=$(echo "$CREATE" | python3 -c "import json,sys; print(json.load(sys.stdin).get('state',''))")

echo "== poll task (max 90s) =="
if [[ "$STATE" == "SUCCEEDED" || "$STATE" == "FAILED" || "$STATE" == "REJECTED" || "$STATE" == "CANCELED" ]]; then
  echo "  create 响应已是终态: $STATE（跳过轮询或仅校验一次 GET）"
  ST="$CREATE"
else
  for i in $(seq 1 90); do
    ST=$(fetch_task_json "$TASK_ID")
    STATE=$(echo "$ST" | python3 -c "import json,sys; print(json.load(sys.stdin).get('state',''))")
    echo "  t=${i}s state=$STATE"
    case "$STATE" in
      SUCCEEDED|FAILED|REJECTED|CANCELED) break ;;
    esac
    sleep 1
  done
fi

if [[ "$STATE" != "SUCCEEDED" ]]; then
  echo "FAIL: 期望 SUCCEEDED，当前 state=$STATE" >&2
  echo "  提示: 若仅网关 GET 503，请 ./htwos.sh stop && ./htwos.sh start --build 更新 gateway" >&2
  exit 1
fi

echo "== Cloud dashboard =="
curl -sfS "$CONSOLE/v1/monitor/tasks/$TASK_ID/dashboard" >"$DASH_FILE"
python3 -m json.tool <"$DASH_FILE" | head -60

TASK_ID="$TASK_ID" GOAL="$GOAL" CONSOLE="$CONSOLE" TRACE="$TRACE" DASH_FILE="$DASH_FILE" python3 - <<'PY'
import json, os
from pathlib import Path

d = json.loads(Path(os.environ["DASH_FILE"]).read_text(encoding="utf-8"))
goal = os.environ["GOAL"]
assert d.get("success"), d
assert d.get("task_id") == os.environ["TASK_ID"]
recv = (d.get("received") or {}).get("content") or ""
assert goal[:2] in recv or any(k in recv for k in ("厨房", "水杯", "导航")), recv
timeline = d.get("timeline") or []
events = d.get("event_log") or []
state = d.get("state")
assert state == "SUCCEEDED", state
assert len(timeline) >= 1, "timeline empty"
assert len(events) >= 1, "event_log empty"
print(f"PASS e2e cloud task_id={os.environ['TASK_ID']} trace={os.environ['TRACE']}")
print(f"打开 UI: {os.environ['CONSOLE']}/")
PY