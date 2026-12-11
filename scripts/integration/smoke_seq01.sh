#!/usr/bin/env bash
# 时序图 01：网关任务接入 → Agent StartAgent → Task Graph → 执行到 SUCCEEDED
# 对照：docs/integration/SEQ01_GATEWAY_FLOW.md
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
RUNTIME_LOG_DIR="${HTWOS_RUNTIME_LOG_DIR:-$REPO_ROOT/deployment/runtime/logs}"

GW="${HTWOS_GATEWAY_URL:-http://127.0.0.1:8080}"
P02="${HTWOS_INTELLIGENCE_URL:-http://127.0.0.1:8091}"
M0="${HTWOS_EVENT_BUS_URL:-http://127.0.0.1:8098}"
CM="${HTWOS_CONTEXT_SERVICE_URL:-http://127.0.0.1:8096}"
MM="${HTWOS_MEMORY_SERVICE_URL:-http://127.0.0.1:8094}"
P05="${HTWOS_MODEL_URL:-http://127.0.0.1:8092}"

TRACE="seq01-$(date +%s)"
IDEM_KEY="seq01-smoke-${TRACE}"
BODY=$(cat <<EOF
{
  "robot_id": "robot-001",
  "source": {
    "channel": "app",
    "application": "AI_APP",
    "user_id": "user-001",
    "auth_scope": ["app.task.create"]
  },
  "input": {
    "type": "text",
    "content": "导航到厨房并抓取桌上的杯子",
    "locale": "zh-CN"
  },
  "constraints": {
    "deadline_ms": 120000,
    "max_retry": 1,
    "safety_profile": "normal",
    "allow_cloud": false
  },
  "priority": 100,
  "idempotency_key": "${IDEM_KEY}"
}
EOF
)

echo "== health =="
GW_HEALTH=$(curl -sf "$GW/v1/health")
echo "$GW_HEALTH" | python3 -m json.tool | head -8
python3 -c "import json,sys; v=json.load(sys.stdin).get('version',''); assert v.endswith('1.0.6-cpp'), f'gateway 未加载新构建(当前 version={v})，请先编译 gateway 并 ./htwos.sh stop && ./htwos.sh start'" <<<"$GW_HEALTH"
curl -sf "$P02/v1/health" >/dev/null
curl -sf "$M0/v1/health" >/dev/null
curl -sf "$CM/v1/health" >/dev/null
curl -sf "$MM/v1/health" >/dev/null
curl -sf "$P05/v1/health" >/dev/null

echo "== intent infer (intent.understand.v1) =="
INFER=$(curl -sS -X POST "$P05/v1/models/intent.understand.v1/infer" \
  -H 'Content-Type: application/json' \
  -d '{"prompt":"导航到厨房并抓取桌上的杯子","task":"intent_understanding"}')
echo "$INFER" | python3 -m json.tool
python3 -c "import json,sys; d=json.load(sys.stdin); o=d.get('output') or {}; assert d.get('success'), d; assert o.get('engine')=='intent_v1', o; assert 'tag_scores' in o" <<<"$INFER"

echo "== POST $GW/v1/tasks =="
RESP_FILE="$(mktemp)"
trap 'rm -f "$RESP_FILE"' EXIT
HTTP_CODE=$(curl -sS -o "$RESP_FILE" -w '%{http_code}' -X POST "$GW/v1/tasks" \
  -H 'Content-Type: application/json' \
  -H "X-Trace-Id: $TRACE" \
  -d "$BODY")
RESP=$(cat "$RESP_FILE")
if [[ "$HTTP_CODE" != "202" && "$HTTP_CODE" != "201" ]]; then
  echo "FAIL: Gateway POST /v1/tasks HTTP $HTTP_CODE（常见：未重启 gateway 或 Task 代理 std::bad_alloc）" >&2
  echo "响应体: ${RESP:-<empty>}" >&2
  tail -n 12 "$RUNTIME_LOG_DIR/gateway.log" >&2 || true
  exit 1
fi
if [[ -z "${RESP// }" ]]; then
  echo "FAIL: Gateway 返回空响应体（请先 ./htwos.sh stop && ./htwos.sh start 后重试）" >&2
  tail -n 12 "$RUNTIME_LOG_DIR/gateway.log" >&2 || true
  exit 1
fi
echo "$RESP" | python3 -m json.tool
TASK_ID=$(echo "$RESP" | python3 -c "import json,sys; print(json.load(sys.stdin)['task_id'])")
python3 -c "
import json,sys
d=json.load(sys.stdin)
g=d.get('goal') or ((d.get('input') or {}).get('content') if isinstance(d.get('input'), dict) else '')
assert g, f'POST 响应应包含 goal/input.content，实际 keys={list(d.keys())}'
assert '杯子' in g or '导航' in g, g
" <<<"$RESP"
echo "  OK POST 响应含 goal"

echo "== poll task (max 60s, GET /v1/tasks/{id} 含 steps) =="
TASK_DIRECT="${HTWOS_TASK_URL:-http://127.0.0.1:8089}"
for i in $(seq 1 60); do
  if ! ST=$(curl -sfS "$GW/v1/tasks/$TASK_ID"); then
    ST=$(curl -sfS "$TASK_DIRECT/v1/tasks/$TASK_ID")
  fi
  STATE=$(echo "$ST" | python3 -c "import json,sys; print(json.load(sys.stdin).get('state',''))")
  STEPS=$(echo "$ST" | python3 -c "import json,sys; d=json.load(sys.stdin); print(len(d.get('steps') or []))")
  echo "  t=${i}s state=$STATE steps=$STEPS"
  case "$STATE" in
    SUCCEEDED|FAILED|REJECTED|CANCELED) break ;;
  esac
  sleep 1
done

echo "== events (task local) =="
curl -sS "http://127.0.0.1:8089/v1/tasks/$TASK_ID/events" | python3 -m json.tool

echo "== events (M0 bus) =="
M0_EV=$(curl -sS "$M0/v1/events?task_id=$TASK_ID")
echo "$M0_EV" | python3 -m json.tool
python3 -c "import json,sys; ev=json.load(sys.stdin).get('events') or []; assert len(ev)>=1, 'expected task events on M0'" <<<"$M0_EV"

AGENT_ID="agent-$TASK_ID"
echo "== context service (task_id=$TASK_ID) =="
curl -sf "$CM/v1/context/$TASK_ID" | python3 -m json.tool

echo "== memory retrieve =="
curl -sS -X POST "$MM/v1/memory/retrieve" \
  -H 'Content-Type: application/json' \
  -d '{"robot_id":"robot-001","goal":"导航到厨房并抓取桌上的杯子"}' | python3 -m json.tool

echo "== agent status $AGENT_ID =="
AGENT_ST=$(curl -sS "$P02/v1/agent/$AGENT_ID/status")
echo "$AGENT_ST" | python3 -m json.tool
python3 -c "import json,sys; d=json.load(sys.stdin); s=d.get('status') or {}; assert s.get('task_graph_id'), s" <<<"$AGENT_ST"

echo "== log trace (时序图 01 关键字) =="
log_must_contain() {
  local file="$1" pattern="$2" hint="$3"
  if [[ ! -f "$file" ]]; then
    echo "FAIL: missing log $file ($hint)" >&2
    exit 1
  fi
  if ! grep -qF "$pattern" "$file"; then
    echo "FAIL: $hint — pattern not in $file: $pattern" >&2
    tail -n 20 "$file" >&2 || true
    exit 1
  fi
  echo "  OK $hint"
}
log_must_contain "$RUNTIME_LOG_DIR/gateway.log" "$TRACE" "P01 网关应记录 trace_id"
log_must_contain "$RUNTIME_LOG_DIR/task.log" "$TASK_ID" "Task 服务应记录 task_id"
log_must_contain "$RUNTIME_LOG_DIR/task.log" "任务接入" "Task 应打印任务接入（含 goal）"
log_must_contain "$RUNTIME_LOG_DIR/task.log" "StartAgent" "Task 编排应调用 P02 StartAgent"
log_must_contain "$RUNTIME_LOG_DIR/intelligence.log" "StartAgent" "P02 Agent StartAgent"
log_must_contain "$RUNTIME_LOG_DIR/intelligence.log" "SubmitTaskGraph" "P02 提交 Task Graph"

if [[ "$STATE" != "SUCCEEDED" ]]; then
  echo "FAIL: expected SUCCEEDED, got $STATE" >&2
  exit 1
fi
if [[ "$STEPS" -lt 2 ]]; then
  echo "FAIL: expected planned steps >= 2" >&2
  exit 1
fi

echo "== seq01 关键日志（时序图 01） =="
HTWOS_TRACE_ID="$TRACE" HTWOS_TASK_ID="$TASK_ID" \
  "$SCRIPT_DIR/seq01_trace_logs.sh" || true

echo "PASS seq01 trace=$TRACE task_id=$TASK_ID"
echo "查看任务: ./htwos.sh task-show $TASK_ID"