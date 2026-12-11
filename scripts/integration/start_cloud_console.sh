#!/usr/bin/env bash
# 启动云端管理平台（FastAPI + 静态 UI，默认 :8200）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
CONSOLE="$REPO_ROOT/services/cloud_console"
PORT="${HTWOS_CLOUD_CONSOLE_PORT:-8200}"

export HTWOS_BRAIN_ROOT="$REPO_ROOT"
ACTIVE_ENV="$REPO_ROOT/deployment/env/active.env"
if [[ -f "$ACTIVE_ENV" ]]; then
  set -a
  # shellcheck disable=SC1090
  source "$ACTIVE_ENV"
  set +a
fi
export PYTHONPATH="$CONSOLE${PYTHONPATH:+:$PYTHONPATH}"

venv_ready() {
  [[ -x "$CONSOLE/.venv/bin/uvicorn" ]] && [[ -x "$CONSOLE/.venv/bin/python" ]]
}

install_deps_user() {
  echo "[cloud-console] 使用用户目录 pip 安装依赖（需联网）…" >&2
  if ! python3 -m pip install --user -r "$CONSOLE/requirements.txt"; then
    echo "[cloud-console] 依赖安装失败。请执行:" >&2
    echo "  sudo apt install python3-venv python3-pip" >&2
    echo "  cd $CONSOLE && python3 -m venv .venv && .venv/bin/pip install -r requirements.txt" >&2
    exit 1
  fi
}

ensure_runtime() {
  if venv_ready; then
    return 0
  fi

  if command -v uvicorn >/dev/null 2>&1 && python3 -c "import fastapi" 2>/dev/null; then
    return 0
  fi

  if python3 -c "import fastapi" 2>/dev/null && python3 -c "import uvicorn" 2>/dev/null; then
    return 0
  fi

  # 半残 venv（无 pip/uvicorn，常见于未装 python3-venv 时创建失败）
  if [[ -d "$CONSOLE/.venv" ]] && ! venv_ready; then
    echo "[cloud-console] 检测到不完整的 .venv，将重建…" >&2
    rm -rf "$CONSOLE/.venv"
  fi

  if python3 -m venv "$CONSOLE/.venv" 2>/dev/null; then
    echo "[cloud-console] 创建虚拟环境并安装依赖…" >&2
    "$CONSOLE/.venv/bin/pip" install -r "$CONSOLE/requirements.txt"
    return 0
  fi

  install_deps_user
}

ensure_runtime

if venv_ready; then
  UVICORN=("$CONSOLE/.venv/bin/uvicorn")
elif command -v uvicorn >/dev/null 2>&1; then
  UVICORN=(uvicorn)
else
  UVICORN=(python3 -m uvicorn)
fi

RUN_PY="python3"
if venv_ready; then
  RUN_PY="$CONSOLE/.venv/bin/python"
fi
if ! PYTHONPATH="$CONSOLE" "$RUN_PY" -c "import app.main" 2>/dev/null; then
  echo "[cloud-console] 应用加载失败，请检查上方 Python 报错:" >&2
  PYTHONPATH="$CONSOLE" "$RUN_PY" -c "import app.main"
fi

echo "[cloud-console] 打开浏览器: http://127.0.0.1:${PORT}/" >&2
exec "${UVICORN[@]}" app.main:app --host 0.0.0.0 --port "$PORT" --app-dir "$CONSOLE"