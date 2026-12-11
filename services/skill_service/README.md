# skill_service

Robot OS **Skill 契约**管理面 HTTP 实现（SVC-301～SVC-310），依据 `docs/RobotOS六组核心契约设计规范.doc` 第二章。

## 文档

- [API 接口文档](docs/API.md)
- [版本履历](CHANGELOG.md)
- [测试范围与验收标准](docs/TEST_SCOPE.md)

## 实现

| 语言 | 路径 | 说明 |
|---|---|---|
| Python（参考/MVP） | `app/` | FastAPI，pytest 15 例 |
| **C++20（运行时目标）** | [`cxx/`](cxx/) | httplib HTTP 服务 + GTest |

## 快速开始（Python）

```bash
pip install -r requirements.txt
uvicorn app.main:app --port 8301
pytest tests/ --cov=app
```

C++ 构建见 [`cxx/README.md`](cxx/README.md)。