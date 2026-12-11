#!/usr/bin/env python3
"""plugins.manifest.json / rcu_profiles 辅助（Linux 联调脚本与打包）。"""
from __future__ import annotations

import json
import os
from pathlib import Path
from typing import Any, Iterable


def repo_root_from_here() -> Path:
    env = os.environ.get("HTWOS_BRAIN_ROOT")
    if env:
        return Path(env).resolve()
    return Path(__file__).resolve().parents[2]


def load_json(path: Path) -> Any:
    with path.open(encoding="utf-8") as f:
        return json.load(f)


def load_manifest(repo: Path | None = None) -> dict:
    root = repo or repo_root_from_here()
    return load_json(root / "deployment" / "plugins.manifest.json")


def load_rcu_profiles(repo: Path | None = None) -> dict:
    root = repo or repo_root_from_here()
    return load_json(root / "deployment" / "rcu_profiles.json")


def exe_basename(plugin: dict) -> str:
    for rel in plugin.get("executable_candidates") or []:
        name = Path(rel.replace("\\", "/")).name
        if name.lower().endswith(".exe"):
            name = name[:-4]
        if name:
            return name
    raise ValueError(f"plugin {plugin.get('plugin_id')}: no executable_candidates")


def rcu_build_dir(rcu: str, profiles: dict | None = None) -> str:
    profiles = profiles or load_rcu_profiles()
    prof = profiles["profiles"].get(rcu)
    if not prof:
        raise KeyError(f"unknown RCU profile: {rcu}")
    return prof["build_dir"]


def rcu_executable_candidates(plugin: dict, rcu: str, profiles: dict | None = None) -> list[str]:
    """Linux RCU 产物路径：services/<proj>/build-<rcu>/<basename>"""
    bdir = rcu_build_dir(rcu, profiles)
    proj = (plugin.get("cmake_project") or "").replace("\\", "/").rstrip("/")
    base = exe_basename(plugin)
    return [f"{proj}/{bdir}/{base}"]


def dev_native_executable_candidates(plugin: dict) -> list[str]:
    """x86_64 / 本机开发产物 services/*/build/"""
    proj = (plugin.get("cmake_project") or "").replace("\\", "/").rstrip("/")
    if not proj:
        return []
    base = exe_basename(plugin)
    return [f"{proj}/build/Release/{base}", f"{proj}/build/{base}"]


def all_executable_candidates(
    plugin: dict, rcu: str | None = None, *, native_host: bool = False
) -> list[str]:
    ordered: list[str] = []
    seen: set[str] = set()
    if native_host:
        for p in dev_native_executable_candidates(plugin):
            if p not in seen:
                seen.add(p)
                ordered.append(p)
    if rcu and not native_host:
        for p in rcu_executable_candidates(plugin, rcu):
            if p not in seen:
                seen.add(p)
                ordered.append(p)
    for p in plugin.get("executable_candidates") or []:
        norm = p.replace("\\", "/")
        if norm not in seen:
            seen.add(norm)
            ordered.append(norm)
    return ordered


def resolve_executable(
    plugin: dict, repo: Path, rcu: str | None = None, *, native_host: bool = False
) -> Path | None:
    env_name = plugin.get("executable_env")
    if env_name:
        override = os.environ.get(env_name)
        if override:
            p = Path(override)
            if p.is_file():
                return p.resolve()
            raise FileNotFoundError(f"{env_name}={override} not found")
    for rel in all_executable_candidates(plugin, rcu, native_host=native_host):
        full = repo / rel.replace("/", os.sep)
        if full.is_file():
            return full.resolve()
    return None


def plugin_by_id(manifest: dict) -> dict[str, dict]:
    return {p["plugin_id"]: p for p in manifest.get("plugins", [])}


def depends_closure(root_ids: Iterable[str], by_id: dict[str, dict]) -> list[str]:
    order: list[str] = []
    seen: set[str] = set()

    def visit(pid: str) -> None:
        if pid in seen:
            return
        seen.add(pid)
        node = by_id.get(pid)
        if not node:
            return
        for dep in node.get("depends_on") or []:
            if dep in by_id:
                visit(dep)
        order.append(pid)

    for rid in root_ids:
        visit(rid)
    return order


def startup_order(manifest: dict, enabled_only: bool = True) -> list[str]:
    by_id = plugin_by_id(manifest)
    roots = [
        p["plugin_id"]
        for p in manifest.get("plugins", [])
        if not enabled_only or p.get("enabled")
    ]
    return depends_closure(roots, by_id)


def start_argv(plugin: dict, repo: Path) -> list[str]:
    args: list[str] = [str(a) for a in (plugin.get("args") or [])]
    if plugin.get("args_append_processes_dir"):
        args.extend(["--processes-dir", str(repo / "processes")])
    if plugin.get("plugin_id") == "task" and not args:
        args.append(str(plugin["port"]))
    return args


def cmake_projects(
    manifest: dict,
    plugin_filter: list[str] | None = None,
    *,
    direct_only: bool = False,
) -> list[str]:
    by_id = plugin_by_id(manifest)
    filter_set: set[str] | None = None
    if plugin_filter:
        if direct_only:
            filter_set = set(plugin_filter)
        else:
            filter_set = set(depends_closure(plugin_filter, by_id))
    paths: list[str] = []
    seen: set[str] = set()
    for p in manifest.get("plugins", []):
        pid = p.get("plugin_id")
        if filter_set is not None and pid not in filter_set:
            continue
        rel = (p.get("cmake_project") or "").replace("\\", "/")
        if not rel or rel in seen:
            continue
        seen.add(rel)
        paths.append(rel)
    return paths


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser()
    parser.add_argument(
        "action",
        choices=[
            "cmake-projects",
            "resolve-exe",
            "startup-order",
            "start-argv",
            "plugin-meta",
        ],
    )
    parser.add_argument("--repo", type=Path, default=None)
    parser.add_argument("--rcu", default=os.environ.get("HTWOS_RCU", "rk3588"))
    parser.add_argument(
        "--native",
        action="store_true",
        help="本机 services/*/build/ 产物（linux --target native）",
    )
    parser.add_argument("--plugins", default="", help="comma-separated plugin_id")
    parser.add_argument(
        "--direct-only",
        action="store_true",
        help="--plugins 时不展开 depends_on（仅列出的插件对应工程）",
    )
    parser.add_argument("--plugin-id", dest="plugin_id", default="")
    args = parser.parse_args()

    repo = args.repo or repo_root_from_here()
    manifest = load_manifest(repo)
    pf = [x.strip() for x in args.plugins.split(",") if x.strip()] or None

    if args.action == "cmake-projects":
        for line in cmake_projects(manifest, pf, direct_only=args.direct_only):
            print(line)
    elif args.action == "startup-order":
        for pid in startup_order(manifest):
            print(pid)
    elif args.action == "start-argv":
        if not args.plugin_id:
            raise SystemExit("--plugin-id required")
        pl = plugin_by_id(manifest)[args.plugin_id]
        print(json.dumps(start_argv(pl, repo), ensure_ascii=False))
    elif args.action == "plugin-meta":
        if not args.plugin_id:
            raise SystemExit("--plugin-id required")
        pl = plugin_by_id(manifest)[args.plugin_id]
        print(
            json.dumps(
                {
                    "port": pl.get("port"),
                    "health_path": pl.get("health_path", "/v1/health"),
                    "optional": bool(pl.get("optional")),
                    "enabled": bool(pl.get("enabled", True)),
                },
                ensure_ascii=False,
            )
        )
    else:
        if not args.plugin_id:
            raise SystemExit("--plugin-id required")
        pl = plugin_by_id(manifest)[args.plugin_id]
        rcu = None if args.native else args.rcu
        path = resolve_executable(pl, repo, rcu, native_host=args.native)
        if path:
            print(path)
        else:
            raise SystemExit(1)