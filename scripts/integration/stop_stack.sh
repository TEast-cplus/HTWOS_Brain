#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${HTWOS_BRAIN_ROOT:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
STATE_FILE="$REPO_ROOT/deployment/runtime/stack.pids.json"

if [[ ! -f "$STATE_FILE" ]]; then
  echo "No stack state: $STATE_FILE"
  exit 0
fi

python3 - <<'PY' "$STATE_FILE"
import json, os, signal, sys
path = sys.argv[1]
data = json.loads(open(path, encoding="utf-8").read())
for ent in data.get("plugins") or []:
    pid = int(ent["pid"])
    try:
        os.kill(pid, signal.SIGTERM)
        print(f"Stop {ent.get('plugin_id')} pid={pid}")
    except OSError:
        pass
PY

rm -f "$STATE_FILE"

MANIFEST="$REPO_ROOT/deployment/plugins.manifest.json"
if [[ -f "$MANIFEST" ]] && command -v ss >/dev/null 2>&1; then
  while read -r port; do
    [[ -z "$port" ]] && continue
    pids=$(ss -tlnp 2>/dev/null | grep -E ":${port}\\b" | sed -n 's/.*pid=\([0-9]*\).*/\1/p' | sort -u) || true
    for p in $pids; do
      kill "$p" 2>/dev/null || true
      echo "Free port ${port} pid=${p}"
    done
  done < <(python3 - <<PY
import json
from pathlib import Path
m = json.loads(Path("$MANIFEST").read_text(encoding="utf-8"))
for p in m.get("plugins") or []:
    if p.get("enabled") and p.get("port"):
        print(p["port"])
PY
)
fi

echo "Stack stopped."