#!/usr/bin/env bash
# 按时序图 01 打印各服务关键日志（对照 docs/integration/SEQ01_GATEWAY_FLOW.md §4）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
LOG_DIR="${HTWOS_RUNTIME_LOG_DIR:-$REPO_ROOT/deployment/runtime/logs}"

TRACE="${HTWOS_TRACE_ID:-}"
TASK_ID="${HTWOS_TASK_ID:-}"

usage() {
  cat <<'EOF'
用法: seq01_trace_logs.sh [选项]

  --trace TRACE_ID    冒烟/请求头里的 X-Trace-Id
  --task TASK_ID      任务 ID（可与 trace 二选一或同时提供）
  -h, --help

环境: HTWOS_RUNTIME_LOG_DIR  HTWOS_BRAIN_ROOT

示例:
  ./htwos.sh seq01-logs --trace seq01-1796809553 --task t-261209-d335c4
  bash scripts/integration/seq01_trace_logs.sh --task t-261209-d335c4
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --trace) TRACE="$2"; shift 2 ;;
    --task) TASK_ID="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "未知参数: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ -z "$TRACE" && -z "$TASK_ID" ]]; then
  echo "需要 --trace 或 --task 至少一个" >&2
  usage >&2
  exit 2
fi

grep_file() {
  local label="$1" file="$2" pattern="$3"
  echo ""
  echo "── $label ── ($file)"
  if [[ ! -f "$file" ]]; then
    echo "  (日志文件不存在)"
    return 0
  fi
  local lines
  lines=$(grep -F "$pattern" "$file" 2>/dev/null | tail -n 8 || true)
  if [[ -z "$lines" ]]; then
    echo "  (未匹配: $pattern)"
    return 0
  fi
  echo "$lines" | while IFS= read -r line; do
    echo "  $line"
  done
}

grep_file_multi() {
  local label="$1" file="$2"
  shift 2
  echo ""
  echo "── $label ── ($file)"
  if [[ ! -f "$file" ]]; then
    echo "  (日志文件不存在)"
    return 0
  fi
  local combined=""
  local pat
  for pat in "$@"; do
    local chunk
    chunk=$(grep -F "$pat" "$file" 2>/dev/null | tail -n 5 || true)
    if [[ -n "$chunk" ]]; then
      combined+="$chunk"$'\n'
    fi
  done
  if [[ -z "${combined// }" ]]; then
    echo "  (未匹配关键字: $*)"
    return 0
  fi
  echo "$combined" | sort -u | tail -n 12 | while IFS= read -r line; do
    [[ -z "$line" ]] && continue
    echo "  $line"
  done
}

echo "== 时序图 01 关键日志 =="
echo "trace_id=${TRACE:-<unset>} task_id=${TASK_ID:-<unset>}"
echo "log_dir=$LOG_DIR"

# 1–3 接入与 Task 创建
if [[ -n "$TRACE" ]]; then
  grep_file_multi "① P01 网关 (CreateTask / trace)" \
    "$LOG_DIR/gateway.log" "$TRACE" "转发创建任务" "创建任务代理完成" "goal="
fi
if [[ -n "$TASK_ID" ]]; then
  grep_file_multi "② Task 生命周期" "$LOG_DIR/task.log" \
    "$TASK_ID" "task.created" "任务接入" "HTTP 已受理创建任务" "goal=" \
    "自动规划完成" "任务进入运行" \
    "StartAgent 完成" "任务执行成功" "任务执行失败"
elif [[ -n "$TRACE" ]]; then
  grep_file_multi "② Task 生命周期" "$LOG_DIR/task.log" \
    "$TRACE" "StartAgent 完成" "自动规划完成" "任务执行成功" "任务执行失败"
fi

# 4–8 P02 Agent / 规划
KEY_P02=(StartAgent InitializeContext RetrieveRelevantMemory \
  IntentUnderstanding ValidatePlanSkills SubmitTaskGraph \
  "GeneratePlan 完成" "goal=" "semantic_goal")
if [[ -n "$TRACE" ]]; then
  grep_file_multi "③ P02 全局规划 (Agent)" "$LOG_DIR/intelligence.log" \
    "$TRACE" "${KEY_P02[@]}"
elif [[ -n "$TASK_ID" ]]; then
  grep_file_multi "③ P02 全局规划 (Agent)" "$LOG_DIR/intelligence.log" \
    "$TASK_ID" "${KEY_P02[@]}"
fi

# 9–12 技能执行
if [[ -n "$TRACE" ]]; then
  grep_file_multi "④ 技能链 (P03)" "$LOG_DIR/skill.log" \
    "$TRACE" "创建技能实例" "task_goal" "技能实例执行成功" \
    "Capability 调用成功" "Capability 调用失败" "provider_id"
  grep_file_multi "④ Task 步骤编排" "$LOG_DIR/task.log" \
    "$TRACE" "TaskGraph 步骤入图" "开始按步骤执行技能链" "正在实例化技能步骤" \
    "技能步骤执行成功" "技能步骤未成功结束" "推送 EventBus" "task.step" \
    "全部步骤执行完成"
elif [[ -n "$TASK_ID" ]]; then
  grep_file_multi "④ 技能链 (P03)" "$LOG_DIR/skill.log" \
    "$TASK_ID" "技能实例执行成功" "Capability 调用失败"
fi

# M0 事件（若有 trace）
if [[ -n "$TRACE" ]]; then
  grep_file "⑤ 事件总线 M0 (日志行)" "$LOG_DIR/event_bus.log" "$TRACE"
  M0_URL="${HTWOS_EVENT_BUS_URL:-http://127.0.0.1:8098}"
  if curl -sf --max-time 3 "$M0_URL/v1/health" >/dev/null 2>&1; then
    echo ""
    echo "── ⑤ M0 API 事件明细 ──"
    if [[ -n "$TASK_ID" ]]; then
      "$SCRIPT_DIR/m0_events_detail.sh" "$TASK_ID" "$TRACE" 2>/dev/null || true
    else
      "$SCRIPT_DIR/m0_events_detail.sh" --trace "$TRACE" 2>/dev/null || true
    fi
  fi
fi

echo ""
echo "提示: ./htwos.sh task-show <task_id>  |  ./htwos.sh m0-events <task_id> [trace]"