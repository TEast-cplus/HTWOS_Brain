#!/usr/bin/env bash
# Cloud Console 自测：单元测试 + HTTP 冒烟（需 Console 已监听 :8200）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
CONSOLE="$REPO_ROOT/services/cloud_console"
PORT="${HTWOS_CLOUD_CONSOLE_PORT:-8200}"
BASE="${HTWOS_CLOUD_CONSOLE_URL:-http://127.0.0.1:${PORT}}"

export HTWOS_BRAIN_ROOT="$REPO_ROOT"
export PYTHONPATH="$CONSOLE${PYTHONPATH:+:$PYTHONPATH}"

PY="python3"
if [[ -x "$CONSOLE/.venv/bin/python" ]]; then
  PY="$CONSOLE/.venv/bin/python"
fi

echo "== [1/3] 单元测试 =="
if "$PY" -c "import pytest" 2>/dev/null; then
  "$PY" -m pytest "$CONSOLE/tests/test_selfcheck.py" -q --tb=short
else
  "$PY" "$CONSOLE/tests/run_selfcheck.py"
fi

echo "== [2/3] HTTP 冒烟 $BASE =="
if ! curl -sf --max-time 5 "$BASE/v1/health" >/dev/null; then
  echo "启动 Cloud Console（后台）…" >&2
  "$SCRIPT_DIR/start_cloud_console.sh" &
  CONSOLE_PID=$!
  trap 'kill $CONSOLE_PID 2>/dev/null || true' EXIT
  for _ in $(seq 1 30); do
    curl -sf --max-time 2 "$BASE/v1/health" >/dev/null && break
    sleep 0.5
  done
fi

curl -sf "$BASE/v1/health" | "$PY" -m json.tool >/dev/null
curl -sf "$BASE/" | grep -q "HTWOS"
curl -sf "$BASE/assets/app.js" | grep -q "decisionListText"
curl -sf "$BASE/v1/monitor/upstream" | "$PY" -c "import json,sys; d=json.load(sys.stdin); assert d.get('success')"

TASKS=$(curl -sf "$BASE/v1/monitor/tasks?limit=5")
echo "$TASKS" | "$PY" -c "import json,sys; d=json.load(sys.stdin); assert 'items' in d"

CODE=$(curl -s -o /dev/null -w "%{http_code}" "$BASE/v1/monitor/demo")
if [[ "$CODE" != "404" && "$CODE" != "200" ]]; then
  echo "FAIL: /v1/monitor/demo 意外 HTTP $CODE" >&2
  exit 1
fi

echo "== [3/3] 可选 E2E（栈在线时） =="
if curl -sf --max-time 3 "${HTWOS_GATEWAY_URL:-http://127.0.0.1:8080}/v1/health" >/dev/null 2>&1; then
  "$SCRIPT_DIR/e2e_cloud_task.sh"
else
  echo "SKIP e2e: Gateway 未起（./htwos.sh start 后可跑 e2e_cloud_task.sh）"
fi

echo "PASS cloud console selfcheck 100%"