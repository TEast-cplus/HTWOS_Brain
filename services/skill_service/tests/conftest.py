import sys
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from app.main import app  # noqa: E402


@pytest.fixture
def client() -> TestClient:
    return TestClient(app)


@pytest.fixture
def read_headers() -> dict[str, str]:
    return {"X-Auth-Scope": "app.skill.read"}


@pytest.fixture
def invoke_headers() -> dict[str, str]:
    return {"X-Auth-Scope": "dev.skill.invoke,app.skill.read,app.skill.control"}