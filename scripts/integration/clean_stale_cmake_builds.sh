#!/usr/bin/env bash
# 清除 Windows/MinGW 残留的 services/*/build* 目录，避免 Linux 上 CMake 编译器检测 UTF-8 报错
set -euo pipefail

REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
DRY_RUN=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    -n|--dry-run) DRY_RUN=1; shift ;;
    -h|--help)
      echo "用法: clean_stale_cmake_builds.sh [--dry-run]"
      exit 0
      ;;
    *) echo "未知参数: $1" >&2; exit 2 ;;
  esac
done

is_stale_cache() {
  local cache="$1"
  grep -qEi 'mingw|win32|MSVC|Windows|C:\\\\|C:/|llvm-mingw|\.exe' "$cache" 2>/dev/null
}

removed=0
while IFS= read -r cache; do
  bdir="$(dirname "$cache")"
  echo "移除非 Linux 缓存: $bdir"
  if [[ "$DRY_RUN" == "0" ]]; then
    rm -rf "$bdir"
  fi
  removed=$((removed + 1))
done < <(find "$REPO_ROOT/services" \( -path '*/build/CMakeCache.txt' -o -path '*/build-*/CMakeCache.txt' \) 2>/dev/null | while read -r c; do
  if is_stale_cache "$c"; then echo "$c"; fi
done)

echo "完成（清理 $removed 个构建目录）。"