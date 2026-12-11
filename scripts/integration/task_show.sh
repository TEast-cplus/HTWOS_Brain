#!/usr/bin/env bash
# 查看任务契约详情、事件、Agent/Context（时序图 01 联调用）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"

GW="${HTWOS_GATEWAY_URL:-http://127.0.0.1:8080}"
TASK="${HTWOS_TASK_URL:-http://127.0.0.1:8089}"
P02="${HTWOS_INTELLIGENCE_URL:-http://127.0.0.1:8091}"
CM="${HTWOS_CONTEXT_SERVICE_URL:-http://127.0.0.1:8096}"
M0="${HTWOS_EVENT_BUS_URL:-http://127.0.0.1:8098}"

TASK_ID="${1:-}"
if [[ -z "$TASK_ID" ]]; then
  cat <<'EOF' >&2
用法: task_show.sh <task_id>

  ./htwos.sh task-show t-261209-d335c4

环境:
  HTWOS_GATEWAY_URL   默认 http://127.0.0.1:8080
  HTWOS_TASK_URL      默认 http://127.0.0.1:8089（Gateway GET 失败时回退）
EOF
  exit 2
fi

fetch_json() {
  local url="$1"
  curl -sfS --max-time "${HTWOS_HTTP_TIMEOUT_SEC:-120}" "$url"
}

echo "== task contract (GET /v1/tasks/$TASK_ID) =="
DETAIL=""
if DETAIL=$(fetch_json "$GW/v1/tasks/$TASK_ID" 2>/dev/null); then
  echo "(via Gateway $GW)"
elif DETAIL=$(fetch_json "$TASK/v1/tasks/$TASK_ID" 2>/dev/null); then
  echo "(via Task $TASK)"
else
  echo "FAIL: 无法从 Gateway 或 Task 获取任务详情" >&2
  exit 1
fi
echo "$DETAIL" | python3 -m json.tool

TRACE=$(echo "$DETAIL" | python3 -c "import json,sys; print(json.load(sys.stdin).get('trace_id') or '')")
STATE=$(echo "$DETAIL" | python3 -c "import json,sys; print(json.load(sys.stdin).get('state') or '')")
GOAL=$(echo "$DETAIL" | python3 -c "
import json,sys
d=json.load(sys.stdin)
g=d.get('goal')
if g:
    print(g)
    raise SystemExit
inp=d.get('input') or {}
print(inp.get('content') if isinstance(inp,dict) else '')
" 2>/dev/null || true)

echo ""
echo "== 任务摘要 =="
echo "  task_id=$TASK_ID  state=$STATE  trace_id=${TRACE:-<none>}"
if [[ -n "${GOAL:-}" ]]; then
  echo "  goal: $GOAL"
else
  echo "  goal: (契约中无 input.content)"
fi

echo ""
echo "== lightweight status (GET /v1/tasks/$TASK_ID/status) =="
if STATUS=$(fetch_json "$GW/v1/tasks/$TASK_ID/status" 2>/dev/null); then
  echo "$STATUS" | python3 -m json.tool
elif STATUS=$(fetch_json "$TASK/v1/tasks/$TASK_ID/status" 2>/dev/null); then
  echo "$STATUS" | python3 -m json.tool
else
  echo "(status 端点不可用，已用上方 contract 中的 state=$STATE)"
fi

echo ""
echo "== task events (GET /v1/tasks/$TASK_ID/events) =="
fetch_json "$TASK/v1/tasks/$TASK_ID/events" | python3 -m json.tool

AGENT_ID="agent-$TASK_ID"
echo ""
echo "== agent (GET /v1/agent/$AGENT_ID/status) =="
if AGENT=$(curl -sfS --max-time 30 "$P02/v1/agent/$AGENT_ID/status" 2>/dev/null); then
  echo "$AGENT" | python3 -m json.tool
else
  echo "(无 Agent 记录或 P02 未启动)"
fi

echo ""
echo "== context (GET /v1/context/$TASK_ID) =="
if CTX=$(curl -sfS --max-time 30 "$CM/v1/context/$TASK_ID" 2>/dev/null); then
  echo "$CTX" | python3 -m json.tool
else
  echo "(Context 不可用)"
fi

echo ""
echo "== M0 events (GET /v1/events?task_id=$TASK_ID) =="
if M0EV=$(curl -sfS --max-time 30 "$M0/v1/events?task_id=$TASK_ID" 2>/dev/null); then
  echo "$M0EV" | python3 -m json.tool
else
  echo "(Event Bus 不可用)"
fi

echo ""
if [[ -n "$TRACE" ]]; then
  "$SCRIPT_DIR/m0_events_detail.sh" "$TASK_ID" "$TRACE" || true
else
  "$SCRIPT_DIR/m0_events_detail.sh" "$TASK_ID" || true
fi

if [[ -n "$TRACE" ]]; then
  echo ""
  HTWOS_TRACE_ID="$TRACE" HTWOS_TASK_ID="$TASK_ID" \
    "$SCRIPT_DIR/seq01_trace_logs.sh"
fi