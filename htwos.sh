#!/usr/bin/env bash
# HTWOS Brain — Linux 编译 / RCU 启停（对齐 htwos.ps1）
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INTEGRATION="$REPO_ROOT/scripts/integration"
export HTWOS_BRAIN_ROOT="$REPO_ROOT"
export PATH="${HOME}/.local/bin:${PATH}"

CMD="${1:-help}"
shift || true

usage() {
  cat <<'EOF'
HTWOS Brain（Linux）

  ./htwos.sh clean-build                 清除 Windows 残留 build/ 缓存
  ./htwos.sh build [build_linux.sh 选项]   推荐：本机 x86 或 RK3588 自动识别
  ./htwos.sh build-native [选项]           等同 --target native
  ./htwos.sh build-rk3588 [选项]           等同 --target rk3588

  ./htwos.sh start [--build] [--dry-run] [--native] [--rcu rk3588]
  ./htwos.sh run [--rcu rk3588]              RCU 上编译并启动
  ./htwos.sh stop
  ./htwos.sh test-seq01          时序图01 冒烟（需已 start）
  ./htwos.sh test-seq02          时序图02 Skill/Cap/Provider 可观测
  ./htwos.sh task-show TASK_ID    任务详情 + 事件 + Agent/Context + 关键日志
  ./htwos.sh seq01-logs [--trace ID] [--task ID]  仅打印时序图01 日志摘要
  ./htwos.sh m0-events TASK_ID [TRACE] | --trace ID   M0 事件总线明细
  ./htwos.sh cloud-console          云端任务监控 UI（默认 :8200）
  ./htwos.sh test-e2e-cloud         云端下发 → 执行完成 → dashboard 校验
  ./htwos.sh help

说明:
  x86_64 默认 native 构建（services/*/build/）
  start 默认不编译（需编译时加 --build）；x86_64 默认本机 build/；板端用 --rcu rk3588
  RK3588 板端默认 RCU 本机构建（services/*/build-rk3588/）
  x86_64 上构建 RK3588: ./htwos.sh build-rk3588（自动交叉编译）

文档: docs/development/BUILD_AND_TEST.md  docs/development/BUILD_ARM_RCU.md
EOF
}

case "$CMD" in
  help|-h|--help)
    usage
    ;;
  clean-build)
    exec "$INTEGRATION/clean_stale_cmake_builds.sh" "$@"
    ;;
  build)
    exec "$INTEGRATION/build_linux.sh" "$@"
    ;;
  build-native)
    exec "$INTEGRATION/build_linux.sh" --target native "$@"
    ;;
  build-rk3588)
    exec "$INTEGRATION/build_linux.sh" --target rk3588 "$@"
    ;;
  start)
    exec "$INTEGRATION/start_stack.sh" "$@"
    ;;
  run)
    RCU="${HTWOS_RCU:-rk3588}"
    extra=()
    while [[ $# -gt 0 ]]; do
      case "$1" in
        --rcu) RCU="$2"; shift 2 ;;
        *) extra+=("$1"); shift ;;
      esac
    done
    HTWOS_RCU="$RCU" "$INTEGRATION/build_linux.sh" --target "$RCU" "${extra[@]}"
    exec "$INTEGRATION/start_stack.sh" --skip-build --rcu "$RCU"
    ;;
  stop)
    exec "$INTEGRATION/stop_stack.sh"
    ;;
  test-seq01)
    exec "$INTEGRATION/smoke_seq01.sh" "$@"
    ;;
  test-seq02)
    exec "$INTEGRATION/smoke_seq02.sh" "$@"
    ;;
  task-show)
    exec "$INTEGRATION/task_show.sh" "$@"
    ;;
  seq01-logs)
    exec "$INTEGRATION/seq01_trace_logs.sh" "$@"
    ;;
  m0-events)
    exec "$INTEGRATION/m0_events_detail.sh" "$@"
    ;;
  cloud-console)
    exec "$INTEGRATION/start_cloud_console.sh" "$@"
    ;;
  test-e2e-cloud)
    exec "$INTEGRATION/e2e_cloud_task.sh" "$@"
    ;;
  *)
    echo "未知命令: $CMD" >&2
    usage >&2
    exit 2
    ;;
esac