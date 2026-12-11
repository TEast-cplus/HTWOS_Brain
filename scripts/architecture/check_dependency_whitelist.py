#!/usr/bin/env python3
"""
架构依赖白名单门禁（开发.md §九）。
检查 services 下 CMake 是否出现明显越权 include 路径（启发式）。
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]

# 服务目录 -> 禁止出现的其它服务 include 片段（粗粒度）
FORBIDDEN_INCLUDES: dict[str, tuple[str, ...]] = {
    "gateway_service_cpp": ("task_service/task_store", "skill/"),
    "skill_service": ("task_service/",),
    "capability_service_cpp": ("skill/", "task_service/"),
    "control_service_cpp": ("skill/", "task_service/"),
}

INCLUDE_RE = re.compile(r'#\s*include\s+[<"]([^>"]+)[>"]')


def service_roots() -> list[Path]:
    root = REPO / "services"
    return [p for p in root.iterdir() if p.is_dir()]


def scan_service(service_dir: Path) -> list[str]:
    name = service_dir.name
    rel_service = name
    if name == "cxx" and "skill_service" in str(service_dir):
        rel_service = "skill_service"
    if name == "cxx" and "provider_service" in str(service_dir.parent):
        rel_service = "provider_service"
    forbidden = FORBIDDEN_INCLUDES.get(rel_service.replace("/cxx", ""), ())
    if not forbidden and rel_service.endswith("_cpp"):
        key = rel_service
        forbidden = FORBIDDEN_INCLUDES.get(key, ())

    violations: list[str] = []
    for path in service_dir.rglob("*"):
        if path.suffix not in {".cpp", ".hpp", ".h", ".cc"}:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for match in INCLUDE_RE.finditer(text):
            inc = match.group(1)
            for bad in forbidden:
                if bad in inc:
                    violations.append(f"{path.relative_to(REPO)}: {inc} (forbidden in {rel_service})")
    return violations


def main() -> int:
    all_v = []
    services = REPO / "services"
    targets = [
        services / "gateway_service_cpp",
        services / "task_service_cpp",
        services / "capability_service_cpp",
        services / "control_service_cpp",
        services / "skill_service" / "cxx",
    ]
    for t in targets:
        if t.is_dir():
            all_v.extend(scan_service(t))
    if all_v:
        print("Architecture dependency check FAILED:")
        for line in all_v:
            print(" ", line)
        return 1
    print("Architecture dependency check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())