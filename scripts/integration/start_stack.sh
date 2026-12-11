#!/usr/bin/env bash
# Linux 一键启动栈（manifest enabled + depends_on；x86 默认本机 build/）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
UTIL="$SCRIPT_DIR/manifest_util.py"
RCU="${HTWOS_RCU:-rk3588}"
DRY_RUN=0
SKIP_BUILD=1
USE_NATIVE=0
EXPLICIT_RCU=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build) SKIP_BUILD=0; shift ;;
    --skip-build) SKIP_BUILD=1; shift ;;
    --dry-run) DRY_RUN=1; shift ;;
    --native) USE_NATIVE=1; shift ;;
    --rcu) RCU="$2"; EXPLICIT_RCU=1; USE_NATIVE=0; shift 2 ;;
    -h|--help)
      cat <<'EOF'
用法: start_stack.sh [选项]

  --build         启动前先全栈编译（默认不编译）
  --skip-build    同默认，仅启动已构建产物
  --dry-run       打印启动命令，不拉起进程
  --native        使用 services/*/build/（x86 本机开发，默认在 x86_64 上自动启用）
  --rcu NAME      使用 services/*/build-<rcu>/（板端或交叉产物；指定后关闭 --native）

环境: HTWOS_BRAIN_ROOT  HTWOS_RCU
EOF
      exit 0
      ;;
    *) echo "未知参数: $1" >&2; exit 2 ;;
  esac
done

HOST_ARCH="$(uname -m)"
if [[ "$EXPLICIT_RCU" == "0" ]] && [[ "$USE_NATIVE" == "0" ]]; then
  case "$HOST_ARCH" in
    x86_64|amd64) USE_NATIVE=1 ;;
  esac
fi

if [[ "$SKIP_BUILD" == "0" ]]; then
  if [[ "$USE_NATIVE" == "1" ]]; then
    echo "== build (native) before start =="
    "$SCRIPT_DIR/build_linux.sh" --target native
  else
    echo "== build (RCU=$RCU) before start =="
    HTWOS_RCU="$RCU" "$SCRIPT_DIR/build_stack.sh" --rcu "$RCU"
  fi
fi

export HTWOS_RCU
export HTWOS_BRAIN_ROOT="$REPO_ROOT"
ACTIVE_ENV="$REPO_ROOT/deployment/env/active.env"
if [[ -f "$ACTIVE_ENV" ]]; then
  set -a
  # shellcheck disable=SC1090
  source "$ACTIVE_ENV"
  set +a
  echo "Sourced deployment env: $ACTIVE_ENV"
fi
STATE_DIR="$REPO_ROOT/deployment/runtime"
LOG_DIR="$STATE_DIR/logs"
mkdir -p "$STATE_DIR" "$LOG_DIR"
STATE_FILE="$STATE_DIR/stack.pids.json"

HEALTH_WAIT="$(python3 - <<PY
import json
from pathlib import Path
m = json.loads(Path("$REPO_ROOT/deployment/plugins.manifest.json").read_text(encoding="utf-8"))
print(int(m.get("startup", {}).get("health_wait_sec", 45)))
PY
)"

wait_http() {
  local url="$1" timeout="$2" i=0
  while (( i < timeout )); do
    if curl -sf --max-time 3 "$url" >/dev/null 2>&1; then return 0; fi
    sleep 0.5
    i=$((i + 1))
  done
  return 1
}

# 避免未 stop 时旧进程仍占端口，health 误判导致新二进制未生效
kill_listeners_on_port() {
  local port="$1"
  if ! command -v ss >/dev/null 2>&1; then
    return 0
  fi
  local pids
  pids=$(ss -tlnp 2>/dev/null | grep -E ":${port}\\b" | sed -n 's/.*pid=\([0-9]*\).*/\1/p' | sort -u) || true
  for p in $pids; do
    if kill -0 "$p" 2>/dev/null; then
      echo "  free port ${port}: SIGTERM pid=${p}"
      kill "$p" 2>/dev/null || true
    fi
  done
  if [[ -n "$pids" ]]; then
    sleep 0.4
  fi
}

STARTED_PIDS=()
cleanup_started() {
  local p
  for p in "${STARTED_PIDS[@]}"; do
    kill "$p" 2>/dev/null || true
  done
}

mapfile -t ORDERED_IDS < <(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" startup-order --repo "$REPO_ROOT")

echo "Startup mode: $(if [[ "$USE_NATIVE" == "1" ]]; then echo native; else echo "rcu=$RCU"; fi)"
echo "Order: ${ORDERED_IDS[*]}"
echo ""

ENTRIES_FILE="$(mktemp)"
trap 'rm -f "$ENTRIES_FILE"; cleanup_started' EXIT

for pid in "${ORDERED_IDS[@]}"; do
  meta_json="$(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" plugin-meta --repo "$REPO_ROOT" --plugin-id "$pid")"
  optional="$(python3 -c "import json,sys; print('1' if json.loads(sys.argv[1]).get('optional') else '0')" "$meta_json")"
  port="$(python3 -c "import json,sys; print(json.loads(sys.argv[1])['port'])" "$meta_json")"
  health_path="$(python3 -c "import json,sys; print(json.loads(sys.argv[1])['health_path'])" "$meta_json")"
  health_url="http://127.0.0.1:${port}${health_path}"

  resolve_args=(--repo "$REPO_ROOT" --plugin-id "$pid")
  if [[ "$USE_NATIVE" == "1" ]]; then
    resolve_args+=(--native)
  else
    resolve_args+=(--rcu "$RCU")
  fi

  if ! exe="$(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" resolve-exe "${resolve_args[@]}" 2>/dev/null)"; then
    if [[ "$optional" == "1" ]]; then
      echo "[optional skip] $pid (executable not found; build or set HTWOS_EXE_*)"
      continue
    fi
    echo "ERROR: $pid executable not found." >&2
    if [[ "$USE_NATIVE" == "1" ]]; then
      echo "  提示: ./htwos.sh build-native" >&2
    else
      echo "  提示: ./htwos.sh build-rk3588 或设置对应 HTWOS_EXE_*" >&2
    fi
    exit 1
  fi

  argv_json="$(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" start-argv --repo "$REPO_ROOT" --plugin-id "$pid")"
  mapfile -t argv < <(python3 -c "import json,sys; [print(a) for a in json.loads(sys.argv[1])]" "$argv_json")

  while IFS= read -r env_line; do
    [[ -z "$env_line" ]] && continue
    export "$env_line"
  done < <(python3 - <<PY
import json
from pathlib import Path
m = json.loads(Path("$REPO_ROOT/deployment/plugins.manifest.json").read_text(encoding="utf-8"))
p = next(x for x in m["plugins"] if x["plugin_id"] == "$pid")
for k, v in (p.get("env") or {}).items():
    print(f"{k}={v}")
PY
)

  if [[ "$DRY_RUN" == "1" ]]; then
    echo "[dry-run] load $pid: $exe ${argv[*]}"
    echo "          health $health_url"
    continue
  fi

  log_file="$LOG_DIR/${pid}.log"
  echo "[load] $pid ($exe) log=$log_file"
  kill_listeners_on_port "$port"
  (
    cd "$REPO_ROOT"
    exec "$exe" "${argv[@]}"
  ) >>"$log_file" 2>&1 &
  proc_pid=$!

  if ! wait_http "$health_url" "$HEALTH_WAIT"; then
    if [[ "$optional" == "1" ]]; then
      echo "  WARN health timeout (optional): $health_url — see $log_file"
      kill "$proc_pid" 2>/dev/null || true
      continue
    fi
    echo "  FAIL health: $health_url (pid $proc_pid)" >&2
    echo "  --- tail $log_file ---" >&2
    tail -n 40 "$log_file" >&2 || true
    kill "$proc_pid" 2>/dev/null || true
    exit 1
  fi

  STARTED_PIDS+=("$proc_pid")
  trap - EXIT
  trap 'rm -f "$ENTRIES_FILE"; cleanup_started' EXIT

  echo "  OK $health_url (pid $proc_pid)"
  python3 - <<PY >>"$ENTRIES_FILE"
import json
print(json.dumps({
    "plugin_id": "$pid",
    "pid": $proc_pid,
    "health_url": "$health_url",
    "executable": """$exe""",
    "log_file": "$log_file",
}, ensure_ascii=False))
PY
done

if [[ "$DRY_RUN" == "0" ]]; then
  python3 - <<PY
import json
from pathlib import Path
entries = []
for line in Path("$ENTRIES_FILE").read_text(encoding="utf-8").splitlines():
    if line.strip():
        entries.append(json.loads(line))
body = {
    "schema_version": "1.0.0",
    "repo_root": "$REPO_ROOT",
    "mode": "native" if "$USE_NATIVE" == "1" else "rcu",
    "rcu": "$RCU",
    "plugins": entries,
}
Path("$STATE_FILE").write_text(json.dumps(body, indent=2), encoding="utf-8")
PY
  trap - EXIT
  rm -f "$ENTRIES_FILE"
  echo ""
  echo "Stack running. State: $STATE_FILE"
  echo "Logs: $LOG_DIR/*.log"
  echo "Stop: ./htwos.sh stop"
  echo "Probe: curl -s http://127.0.0.1:8080/v1/health"
fi