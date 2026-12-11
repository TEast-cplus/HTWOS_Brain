#!/usr/bin/env python3
"""无 pytest 依赖时运行 test_selfcheck 内用例。"""
from __future__ import annotations

import asyncio
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from test_selfcheck import (  # noqa: E402
    test_build_dashboard_mock_upstream,
    test_collect_decisions_structure,
    test_decision_text_has_no_manual_index,
    test_done_pending_line_no_duplicate_done,
    test_intent_planning_block_fields,
    test_navigate_only_operational_label,
    test_operational_step_labels,
    test_place_goal_operational_label,
    test_static_assets_exist,
)

TESTS = [
    test_operational_step_labels,
    test_decision_text_has_no_manual_index,
    test_collect_decisions_structure,
    test_intent_planning_block_fields,
    test_build_dashboard_mock_upstream,
    test_navigate_only_operational_label,
    test_done_pending_line_no_duplicate_done,
    test_place_goal_operational_label,
    test_static_assets_exist,
]


def main() -> int:
    failed = 0
    for fn in TESTS:
        name = fn.__name__
        try:
            fn()
            print(f"OK  {name}")
        except Exception as exc:
            failed += 1
            print(f"FAIL {name}: {exc}", file=sys.stderr)
    if failed:
        print(f"\n{failed} failed", file=sys.stderr)
        return 1
    print(f"\nPASS {len(TESTS)} tests")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())