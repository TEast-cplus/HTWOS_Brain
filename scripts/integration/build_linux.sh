#!/usr/bin/env bash
# Linux 统一编译：x86_64 本机开发（services/*/build/）与 RK3588 等 RCU（build-<rcu>/）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
UTIL="$SCRIPT_DIR/manifest_util.py"

TARGET="${HTWOS_BUILD_TARGET:-auto}"
RCU="${HTWOS_RCU:-rk3588}"
CONFIG="${HTWOS_BUILD_CONFIG:-Release}"
CROSS="${HTWOS_CROSS:-0}"
JOBS="${HTWOS_BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}"
PLUGINS_CSV=""
PLUGIN_DIRECT_ONLY=0
STAGE_DIR=""
RUN_CTEST=0
SYSROOT="${HTWOS_SYSROOT:-}"

usage() {
  cat <<'EOF'
用法: build_linux.sh [选项]

  --target auto|native|rk3588|rdks100|rdks600
      auto   默认：x86_64 -> native；aarch64 -> RCU 本机（HTWOS_RCU，默认 rk3588）
      native 开发机本机构建，产物 services/*/build/
      rk3588 等  RCU 产物 services/*/build-<rcu>/

  --rcu rk3588|rdks100|rdks600   auto 在板端时使用的 RCU（默认 rk3588）
  --config Release|Debug|RelWithDebInfo
  --cross              x86_64 上为 RCU 交叉编译 aarch64（需 aarch64-linux-gnu-g++）
  --sysroot PATH
  --plugins id1,id2
  --no-deps        与 --plugins 合用：不构建 depends_on（只编列出的插件工程）
  --jobs N
  --stage DIR          收集可执行文件到目录
  --ctest
  -h, --help

环境:
  HTWOS_BRAIN_ROOT  HTWOS_BUILD_TARGET  HTWOS_RCU  HTWOS_CROSS
  HTWOS_CMAKE_EXTRA  传给 cmake 的额外参数（如 -DHTWOS_PREFER_VENDOR_DEPS=OFF、-DTASK_SERVICE_BUILD_TESTS=ON）
  HTWOS_GITHUB_MIRROR  可选，FetchContent 的 Git 前缀（如 https://ghproxy.com/https://github.com）

示例:
  # Ubuntu x86_64 开发机
  ./scripts/integration/build_linux.sh
  ./scripts/integration/build_linux.sh --target native --plugins task

  # RK3588 板端 SSH 登录后
  ./scripts/integration/build_linux.sh
  ./scripts/integration/build_linux.sh --target rk3588

  # x86_64 交叉编译 RK3588
  ./scripts/integration/build_linux.sh --target rk3588 --cross
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --target) TARGET="$2"; shift 2 ;;
    --rcu) RCU="$2"; shift 2 ;;
    --config) CONFIG="$2"; shift 2 ;;
    --cross) CROSS=1; shift ;;
    --sysroot) SYSROOT="$2"; shift 2 ;;
    --plugins) PLUGINS_CSV="$2"; shift 2 ;;
    --no-deps) PLUGIN_DIRECT_ONLY=1; shift ;;
    --jobs) JOBS="$2"; shift 2 ;;
    --stage) STAGE_DIR="$2"; shift 2 ;;
    --ctest) RUN_CTEST=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "未知参数: $1" >&2; usage >&2; exit 2 ;;
  esac
done

export PATH="${HOME}/.local/bin:${PATH}"
if command -v gcc-10 >/dev/null 2>&1 && command -v g++-10 >/dev/null 2>&1; then
  export CC="${CC:-gcc-10}"
  export CXX="${CXX:-g++-10}"
fi
HOST_ARCH="$(uname -m)"

should_remove_build_dir() {
  local bdir="$1"
  [[ -f "$bdir/CMakeCache.txt" ]] || return 1
  grep -qEi 'mingw|win32|MSVC|Windows|C:\\\\|C:/|llvm-mingw|\.exe' "$bdir/CMakeCache.txt" 2>/dev/null
}

resolve_auto_target() {
  case "$HOST_ARCH" in
    aarch64|arm64) echo "rcu" ;;
    x86_64|amd64) echo "native" ;;
    *) echo "native" ;;
  esac
}

is_rcu_profile() {
  case "$1" in
    rk3588|rdks100|rdks600) return 0 ;;
    *) return 1 ;;
  esac
}

if [[ "$TARGET" == "auto" ]]; then
  resolved="$(resolve_auto_target)"
  if [[ "$resolved" == "rcu" ]]; then
    TARGET="$RCU"
  else
    TARGET="native"
  fi
fi

if [[ "$TARGET" == "native" ]]; then
  for c in cmake g++ python3; do
    command -v "$c" >/dev/null 2>&1 || {
      echo "缺少 $c；请安装 build-essential / cmake，或设置 PATH（含 ~/.local/bin）。" >&2
      exit 1
    }
  done

  CMAKE_PROJECTS=()
  if [[ -n "$PLUGINS_CSV" ]]; then
    direct_arg=()
    [[ "$PLUGIN_DIRECT_ONLY" == "1" ]] && direct_arg=(--direct-only)
    mapfile -t CMAKE_PROJECTS < <(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" cmake-projects --repo "$REPO_ROOT" --plugins "$PLUGINS_CSV" "${direct_arg[@]}")
  else
    mapfile -t CMAKE_PROJECTS < <(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" cmake-projects --repo "$REPO_ROOT")
  fi

  echo "== HTWOS Linux native build =="
  echo "repo:     $REPO_ROOT"
  echo "host:     $HOST_ARCH"
  echo "config:   $CONFIG"
  echo "CC/CXX:   ${CC:-未设}/${CXX:-未设}"
  echo "cmake:    $(command -v cmake) ($(cmake --version 2>/dev/null | head -1))"
  echo "projects: ${#CMAKE_PROJECTS[@]}"
  echo ""

  for rel in "${CMAKE_PROJECTS[@]}"; do
    dir="$REPO_ROOT/$rel"
    [[ -f "$dir/CMakeLists.txt" ]] || { echo "[skip] missing CMakeLists: $rel"; continue; }
    bdir="$dir/build"
    if should_remove_build_dir "$bdir"; then
      echo "移除非 Linux 构建缓存: $bdir"
      rm -rf "$bdir"
    fi
    echo "=== cmake: $rel -> build ==="
    echo "    （默认 HTWOS_PREFER_VENDOR_DEPS：使用 capability_service_cpp/vendor，无需 GitHub）"
    # shellcheck disable=SC2086
    cmake -S "$dir" -B "$bdir" -DCMAKE_BUILD_TYPE="$CONFIG" \
      ${HTWOS_CMAKE_EXTRA:-}
    cmake --build "$bdir" -j"$JOBS"
    if [[ "$RUN_CTEST" == "1" ]] && [[ -f "$bdir/CTestTestfile.cmake" ]]; then
      ctest --test-dir "$bdir" --output-on-failure
    fi
  done

  echo ""
  echo "Build finished (native, ${#CMAKE_PROJECTS[@]} project(s))."
  exit 0
fi

if is_rcu_profile "$TARGET"; then
  RCU="$TARGET"
elif [[ "$TARGET" == "rcu" ]]; then
  :
else
  echo "无效 --target: $TARGET" >&2
  exit 2
fi

if [[ "$HOST_ARCH" == "x86_64" || "$HOST_ARCH" == "amd64" ]]; then
  if [[ "$CROSS" == "0" ]]; then
    echo "x86_64 主机构建 RCU=$RCU：自动启用 --cross（仅生成 aarch64 产物）。" >&2
    CROSS=1
  fi
fi

rcu_args=(--rcu "$RCU" --config "$CONFIG" --jobs "$JOBS")
[[ "$CROSS" == "1" ]] && rcu_args+=(--cross)
[[ -n "$SYSROOT" ]] && rcu_args+=(--sysroot "$SYSROOT")
[[ -n "$PLUGINS_CSV" ]] && rcu_args+=(--plugins "$PLUGINS_CSV")
[[ -n "$STAGE_DIR" ]] && rcu_args+=(--stage "$STAGE_DIR")
[[ "$RUN_CTEST" == "1" ]] && rcu_args+=(--ctest)

exec "$SCRIPT_DIR/build_stack.sh" "${rcu_args[@]}"