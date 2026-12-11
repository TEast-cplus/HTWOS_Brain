#!/usr/bin/env python3
"""粗检：services 下不应新增与 Protobuf 包同名的顶层 message struct（迁移门禁）。"""
from __future__ import annotations

import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SERVICES = REPO / "services"
PROTO_ROOT = REPO / "interfaces" / "proto" / "htwos"
if not PROTO_ROOT.is_dir():
    PROTO_ROOT = (
        REPO / "docs" / "Robot_OS_V1.0_Protobuf_" / "robot_os_v1_proto" / "proto" / "htwos"
    )

FORBIDDEN_NAMES: set[str] = set()
for proto in PROTO_ROOT.rglob("*.proto"):
    text = proto.read_text(encoding="utf-8")
    for m in re.finditer(r"^message\s+(\w+)\s*\{", text, re.MULTILINE):
        FORBIDDEN_NAMES.add(m.group(1))

# 允许：测试、内部 store 错误、非契约命名
ALLOW_SUFFIX = ("Error", "Info", "Config", "Options", "Test", "Fixture", "Builder")
ALLOW_NAMES = {
    "HttpServer",
    "ProcessRegistry",
    "StoreErrorInfo",
}

PATTERN = re.compile(
    r"^\s*struct\s+(" + "|".join(sorted(re.escape(n) for n in FORBIDDEN_NAMES)) + r")\s*[\s{;]",
    re.MULTILINE,
)

violations: list[str] = []
for cpp in list(SERVICES.rglob("*.hpp")) + list(SERVICES.rglob("*.h")):
    if "vendor" in cpp.parts or "build" in cpp.parts:
        continue
    content = cpp.read_text(encoding="utf-8", errors="ignore")
    for m in PATTERN.finditer(content):
        name = m.group(1)
        if name in ALLOW_NAMES or any(name.endswith(s) for s in ALLOW_SUFFIX):
            continue
        if "迁移" in content[:800] or "@deprecated" in content:
            continue
        violations.append(f"{cpp.relative_to(REPO)}: struct {name}")

if violations:
    print("Contract single-source violations (use htwos::contract::v1):", file=sys.stderr)
    for v in violations:
        print(" ", v, file=sys.stderr)
    sys.exit(1)

print("check_contract_single_source: OK (no new forbidden struct names)")