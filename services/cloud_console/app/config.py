import json
import os
from dataclasses import dataclass
from pathlib import Path


def _repo_root() -> Path:
    env = os.getenv("HTWOS_BRAIN_ROOT")
    if env:
        return Path(env)
    return Path(__file__).resolve().parents[3]


def _load_ports_file() -> dict:
    path = _repo_root() / "deployment" / "ros_v1_ports.json"
    if not path.is_file():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        return data.get("services") or {}
    except (json.JSONDecodeError, OSError):
        return {}


_PORTS = _load_ports_file()


@dataclass(frozen=True)
class Settings:
    gateway_url: str = os.getenv("HTWOS_GATEWAY_URL", _PORTS.get("robot-gateway", "http://127.0.0.1:8080"))
    task_url: str = os.getenv("HTWOS_TASK_URL", _PORTS.get("task_service_cpp", "http://127.0.0.1:8089"))
    event_bus_url: str = os.getenv("HTWOS_EVENT_BUS_URL", "http://127.0.0.1:8098")
    context_url: str = os.getenv("HTWOS_CONTEXT_SERVICE_URL", "http://127.0.0.1:8096")
    intelligence_url: str = os.getenv(
        "HTWOS_INTELLIGENCE_URL", _PORTS.get("robot-intelligence", "http://127.0.0.1:8091")
    )
    skill_url: str = os.getenv(
        "HTWOS_SKILL_URL", _PORTS.get("robot-skill-runtime", "http://127.0.0.1:8301")
    )
    platform_url: str = os.getenv(
        "HTWOS_PLATFORM_URL", _PORTS.get("robot-platform", "http://127.0.0.1:8090")
    )
    http_timeout_sec: float = float(os.getenv("HTWOS_HTTP_TIMEOUT_SEC", "30"))
    demo_dashboard_path: Path = _repo_root() / "data" / "cloud_console" / "demo_dashboard.json"
    static_dir: Path = Path(__file__).resolve().parent.parent / "static"


settings = Settings()