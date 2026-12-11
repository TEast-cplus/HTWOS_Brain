#!/usr/bin/env bash
# 时序图 02：Skill → Capability → Provider 全链路可观测（observe_scene）
set -euo pipefail

SKILL="${HTWOS_SKILL_URL:-http://127.0.0.1:8301}"
CAP="${HTWOS_CAPABILITY_URL:-http://127.0.0.1:8077}"
M0="${HTWOS_EVENT_BUS_URL:-http://127.0.0.1:8098}"
PROV="${HTWOS_PROVIDER_URL:-http://127.0.0.1:8401}"
TRACE="seq02-$(date +%s)"
HEADERS=(-H 'Content-Type: application/json' -H 'X-Auth-Scope: dev.skill.invoke,app.skill.read')

echo "== health =="
curl -sf "$SKILL/v1/health" >/dev/null
curl -sf "$CAP/v1/health" >/dev/null
curl -sf "$M0/v1/health" >/dev/null
PROV_UP=0
if curl -sf "$PROV/v1/health" >/dev/null 2>&1; then
  PROV_UP=1
  echo "  provider: ok"
else
  echo "  provider: skip (optional)"
fi

BODY=$(cat <<EOF
{
  "robot_id": "robot-001",
  "trace_id": "$TRACE",
  "input": {
    "camera_id": "front",
    "_postconditions": { "scene_captured": true }
  },
  "test_mode": true
}
EOF
)

echo "== POST observe_scene (trace=$TRACE) =="
CREATE=$(curl -sS -X POST "$SKILL/v1/skills/observe_scene/instances" \
  "${HEADERS[@]}" -d "$BODY")
echo "$CREATE" | python3 -m json.tool
INSTANCE_ID=$(echo "$CREATE" | python3 -c "import json,sys; print(json.load(sys.stdin)['instance_id'])")

echo "== poll skill instance =="
for i in $(seq 1 60); do
  ST=$(curl -sS "$SKILL/v1/skills/instances/$INSTANCE_ID" -H 'X-Auth-Scope: dev.skill.invoke,app.skill.read')
  STATE=$(echo "$ST" | python3 -c "import json,sys; print(json.load(sys.stdin).get('state',''))")
  echo "  t=${i}s state=$STATE"
  case "$STATE" in SUCCEEDED|FAILED|CANCELED) break ;; esac
  sleep 0.2
done
if [[ "$STATE" != "SUCCEEDED" ]]; then
  echo "FAIL: skill terminal state=$STATE" >&2
  exit 1
fi

echo "== capability invocations (trace) =="
INV=$(curl -sS "$CAP/v1/invocations?trace_id=$TRACE")
echo "$INV" | python3 -m json.tool
python3 -c "import json,sys; d=json.load(sys.stdin); n=len(d.get('items') or []); assert n>=2, f'expected >=2 invocations, got {n}'" <<<"$INV"

echo "== M0 execution-chain =="
CHAIN=$(curl -sS "$M0/v1/execution-chain?trace_id=$TRACE")
echo "$CHAIN" | python3 -m json.tool
export PROV_UP
echo "$CHAIN" | python3 -c "
import json, sys, os
d = json.load(sys.stdin)
obs = d.get('observability') or {}
assert obs.get('skill_runtime'), obs
assert obs.get('capability_runtime'), obs
if int(os.environ.get('PROV_UP', '0')):
    assert obs.get('provider_manager'), 'expected provider events when provider is up'
assert d.get('event_count', 0) >= 4, d
"

echo "PASS seq02 trace=$TRACE instance_id=$INSTANCE_ID"