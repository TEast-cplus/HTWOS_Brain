#!/usr/bin/env python3
"""对照《设计思路》关键工程落点做静态检查（非全量验收）。"""
from __future__ import annotations

import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def main() -> int:
    errors: list[str] = []

    gap_doc = REPO / "docs" / "implementation" / "DESIGN_ALIGNMENT_GAP.md"
    if not gap_doc.is_file():
        errors.append("missing docs/implementation/DESIGN_ALIGNMENT_GAP.md")

    proto_root = REPO / "interfaces" / "proto" / "htwos"
    proto_count = len(list(proto_root.rglob("*.proto"))) if proto_root.is_dir() else 0
    if proto_count < 10:
        errors.append(
            f"interfaces/proto has {proto_count} .proto (need 10); "
            "run: python scripts/architecture/sync_contract_proto.py"
        )

    mapping = REPO / "deployment" / "process_contract_mapping.json"
    if not mapping.is_file():
        errors.append("missing deployment/process_contract_mapping.json")

    task_types = (REPO / "services" / "task_service_cpp" / "include" / "htwos" / "task_service" / "types.hpp").read_text(
        encoding="utf-8"
    )
    if "INTERRUPTED" not in task_types:
        errors.append("TaskState::INTERRUPTED not defined (设计思路 图05 L3)")

    arb = REPO / "services" / "control_service_cpp" / "include" / "htwos" / "control" / "action_arbitration.hpp"
    if not arb.is_file():
        errors.append("missing control action_arbitration.hpp (设计思路 M7 仲裁)")

    control_http = (
        REPO / "services" / "control_service_cpp" / "src" / "http_server.cpp"
    ).read_text(encoding="utf-8")
    if "/v1/actions/arbitrate" not in control_http:
        errors.append("missing POST /v1/actions/arbitrate in control http_server")

    task_http = (
        REPO / "services" / "task_service_cpp" / "src" / "http_api.cpp"
    ).read_text(encoding="utf-8")
    if "/safety_incident" not in task_http:
        errors.append("missing POST .../safety_incident in task http_api")

    if errors:
        print("check_design_alignment FAILED:", file=sys.stderr)
        for e in errors:
            print(" ", e, file=sys.stderr)
        return 1

    print("check_design_alignment OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())