#!/usr/bin/env bash
# Linux aarch64 RCU 一键编译（清单驱动，对齐 build_stack.ps1）
# 目标 RCU: rk3588 | rdks100 | rdks600
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
UTIL="$SCRIPT_DIR/manifest_util.py"

RCU="${HTWOS_RCU:-rk3588}"
CONFIG="${HTWOS_BUILD_CONFIG:-Release}"
CROSS="${HTWOS_CROSS:-0}"
SYSROOT="${HTWOS_SYSROOT:-}"
JOBS="${HTWOS_BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}"
PLUGINS_CSV=""
STAGE_DIR=""
RUN_CTEST=0

usage() {
  cat <<'EOF'
用法: build_stack.sh [选项]

  --rcu rk3588|rdks100|rdks600    RCU 平台（默认 rk3588 或环境变量 HTWOS_RCU）
  --config Release|Debug|RelWithDebInfo
  --cross                         x86_64 主机交叉编译 aarch64（需 aarch64-linux-gnu-g++）
  --sysroot PATH                  交叉编译 sysroot（设置 HTWOS_SYSROOT）
  --plugins id1,id2               仅构建子图（自动含 depends_on）
  --jobs N                        并行编译（默认 nproc）
  --stage DIR                     将已编译可执行文件收集到目录（便于 scp 到 RCU）
  --ctest                         各服务构建后运行 ctest（RCU 上较慢，默认跳过）
  -h, --help

环境:
  HTWOS_BRAIN_ROOT   仓库根
  HTWOS_RCU          同 --rcu
  HTWOS_CROSS=1      同 --cross

示例（在 RK3588 RCU 上本机编译）:
  ./scripts/integration/build_stack.sh --rcu rk3588

示例（在 x86_64 CI 交叉编译 S100）:
  HTWOS_CROSS=1 HTWOS_SYSROOT=/opt/s100-sysroot ./scripts/integration/build_stack.sh --rcu rdks100 --cross
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --rcu) RCU="$2"; shift 2 ;;
    --config) CONFIG="$2"; shift 2 ;;
    --cross) CROSS=1; shift ;;
    --sysroot) SYSROOT="$2"; shift 2 ;;
    --plugins) PLUGINS_CSV="$2"; shift 2 ;;
    --jobs) JOBS="$2"; shift 2 ;;
    --stage) STAGE_DIR="$2"; shift 2 ;;
    --ctest) RUN_CTEST=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "未知参数: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ ! -f "$UTIL" ]]; then
  echo "missing $UTIL" >&2
  exit 1
fi

HOST_ARCH="$(uname -m)"
if [[ "$CROSS" == "1" ]]; then
  if ! command -v aarch64-linux-gnu-g++ >/dev/null 2>&1; then
    echo "需要 aarch64-linux-gnu-g++（例如: sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu）" >&2
    exit 1
  fi
elif [[ "$HOST_ARCH" != "aarch64" && "$HOST_ARCH" != "arm64" ]]; then
  echo "当前主机架构为 $HOST_ARCH；请使用 build_linux.sh（x86 自动 --cross），或在此脚本加 --cross。" >&2
  exit 1
fi

PROFILES_JSON="$REPO_ROOT/deployment/rcu_profiles.json"
if ! python3 -c "import json; p=json.load(open('$PROFILES_JSON')); assert '$RCU' in p['profiles']" 2>/dev/null; then
  echo "无效 --rcu: $RCU（见 deployment/rcu_profiles.json）" >&2
  exit 1
fi

read -r BUILD_DIR NATIVE_TC CROSS_TC CXX_FLAGS <<<"$(python3 - <<PY
import json
from pathlib import Path
p = json.loads(Path("$PROFILES_JSON").read_text(encoding="utf-8"))["profiles"]["$RCU"]
print(p["build_dir"], p["native_toolchain"], p["cross_toolchain"], p.get("cxx_flags", ""))
PY
)"

if [[ "$CROSS" == "1" ]]; then
  TOOLCHAIN_FILE="$REPO_ROOT/$CROSS_TC"
else
  TOOLCHAIN_FILE="$REPO_ROOT/$NATIVE_TC"
fi

if [[ ! -f "$TOOLCHAIN_FILE" ]]; then
  echo "toolchain not found: $TOOLCHAIN_FILE" >&2
  exit 1
fi

export HTWOS_RCU="$RCU"
if [[ -n "$SYSROOT" ]]; then
  export HTWOS_SYSROOT="$SYSROOT"
fi

CMAKE_PROJECTS=()
if [[ -n "$PLUGINS_CSV" ]]; then
  mapfile -t CMAKE_PROJECTS < <(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" cmake-projects --repo "$REPO_ROOT" --plugins "$PLUGINS_CSV")
else
  mapfile -t CMAKE_PROJECTS < <(HTWOS_BRAIN_ROOT="$REPO_ROOT" python3 "$UTIL" cmake-projects --repo "$REPO_ROOT")
fi

if [[ ${#CMAKE_PROJECTS[@]} -eq 0 ]]; then
  echo "未发现 cmake_project（检查 plugins.manifest.json）" >&2
  exit 1
fi

echo "== HTWOS RCU build =="
echo "repo:       $REPO_ROOT"
echo "rcu:        $RCU ($BUILD_DIR)"
echo "config:     $CONFIG"
echo "cross:      $CROSS"
echo "toolchain:  $TOOLCHAIN_FILE"
echo "projects:   ${#CMAKE_PROJECTS[@]}"
echo ""

for rel in "${CMAKE_PROJECTS[@]}"; do
  dir="$REPO_ROOT/$rel"
  if [[ ! -f "$dir/CMakeLists.txt" ]]; then
    echo "[skip] missing CMakeLists: $rel"
    continue
  fi
  bdir="$dir/$BUILD_DIR"
  echo "=== cmake: $rel -> $BUILD_DIR ==="
  cmake -S "$dir" -B "$bdir" \
    -DCMAKE_BUILD_TYPE="$CONFIG" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DHTWOS_RCU="$RCU"
  cmake --build "$bdir" -j"$JOBS"
  if [[ "$RUN_CTEST" == "1" ]] && [[ -f "$bdir/CTestTestfile.cmake" ]]; then
    ctest --test-dir "$bdir" --output-on-failure
  fi
done

if [[ -n "$STAGE_DIR" ]]; then
  mkdir -p "$STAGE_DIR"
  MANIFEST="$REPO_ROOT/deployment/plugins.manifest.json"
  mapfile -t PLUGIN_IDS < <(python3 - <<'PY'
import json, os
from pathlib import Path
m = json.loads(Path(os.environ["MANIFEST"]).read_text(encoding="utf-8"))
for p in m["plugins"]:
    print(p["plugin_id"])
PY
)
  export MANIFEST
  for pid in "${PLUGIN_IDS[@]}"; do
  if ! exe="$(HTWOS_BRAIN_ROOT="$REPO_ROOT" HTWOS_RCU="$RCU" python3 "$UTIL" resolve-exe --repo "$REPO_ROOT" --rcu "$RCU" --plugin-id "$pid" 2>/dev/null)"; then
      continue
    fi
    dest="$STAGE_DIR/$(basename "$exe")"
    cp -f "$exe" "$dest"
    chmod +x "$dest"
    echo "staged: $dest"
  done
  echo "stage complete: $STAGE_DIR"
fi

echo ""
echo "Build stack finished (${#CMAKE_PROJECTS[@]} project(s), RCU=$RCU)."