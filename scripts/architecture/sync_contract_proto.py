#!/usr/bin/env python3
"""将 docs 中的 Robot OS V1.0 Protobuf 包同步到 interfaces/proto（单一事实来源）。"""
from __future__ import annotations

import hashlib
import shutil
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SRC_PKG = REPO / "docs" / "Robot_OS_V1.0_Protobuf_" / "robot_os_v1_proto"
DST = REPO / "interfaces" / "proto"

FILES_TOP = [
    "CONTRACT_CATALOG.md",
    "SHA256SUMS.txt",
    "buf.yaml",
    "README.md",
    "README_zh-CN.md",
]


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    if not SRC_PKG.is_dir():
        raise SystemExit(f"missing source package: {SRC_PKG}")

    src_proto = SRC_PKG / "proto" / "htwos"
    dst_proto = DST / "htwos"
    dst_proto.parent.mkdir(parents=True, exist_ok=True)
    if dst_proto.exists():
        shutil.rmtree(dst_proto)
    shutil.copytree(src_proto, dst_proto)

    DST.mkdir(parents=True, exist_ok=True)
    for name in FILES_TOP:
        shutil.copy2(SRC_PKG / name, DST / name)

    scripts_dst = DST / "scripts"
    scripts_dst.mkdir(parents=True, exist_ok=True)
    shutil.copy2(SRC_PKG / "scripts" / "validate.sh", scripts_dst / "validate.sh")

    sums_path = DST / "SHA256SUMS.txt"
    errors: list[str] = []
    for line in sums_path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        digest, rel = line.split(None, 1)
        rel = rel.replace("proto/", "")
        target = DST / rel.replace("/", "\\") if "\\" in str(DST) else DST / rel
        if not target.is_file():
            errors.append(f"missing after sync: {rel}")
            continue
        if sha256_file(target) != digest:
            errors.append(f"sha256 mismatch: {rel}")

    if errors:
        for e in errors:
            print("ERROR:", e)
        return 1

    count = len(list(dst_proto.rglob("*.proto")))
    print(f"sync OK: {count} proto file(s) -> {DST}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())