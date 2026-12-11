# task_service_cpp

C++20 实现的 **Robot OS V1.0 Task 契约组**（SVC-003）HTTP 服务，对齐 `docs/_contract_extract.txt` §1.3–§1.5。

- **契约原生 JSON**：`POST /v1/tasks` 返回 **202**，`state` 为 14 态权威枚举（`SUCCEEDED` / `CANCELED` 等）。
- **Python MVP 兼容**：请求体含 `goal` + `steps` 时自动走 Legacy 信封（`201`，`status: COMPLETED`），与 `services/task_service` 测试语义一致。
- **默认端口**：`8089`（Python 参考实现为 `8088`）。

## 代码规范

遵循仓库 [`rules/hantewin-cpp-*.mdc`](../../rules/)（命名、排版、注释、文件头）。格式化：

```powershell
.\scripts\format.ps1
```

## 构建

需要 **CMake ≥ 3.20**、**C++20** 编译器（MSVC 2019+、GCC 11+、Clang 14+）。

```powershell
cd e:\HTWOS_brain\services\task_service_cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

运行：

```powershell
.\build\Release\task_service_cpp.exe 8089
```

## 目录

| 路径 | 说明 |
|------|------|
| `include/htwos/task_service/` | 类型、调度器、存储、HTTP 注册 |
| `src/` | 实现与 `main` |
| `third_party/` | `json.hpp`、`httplib.h`（已 vendored） |
| `tests/` | GoogleTest（调度器 + HTTP 冒烟） |

## 契约创建示例

```json
POST /v1/tasks
{
  "robot_id": "robot-001",
  "source": { "channel": "app", "application": "AI_APP", "user_id": "user-001", "auth_scope": ["app.task.create"] },
  "input": { "type": "text", "content": "去桌子旁边拿杯子", "locale": "zh-CN" },
  "constraints": { "deadline_ms": 60000, "max_retry": 2, "safety_profile": "normal", "allow_cloud": false },
  "priority": 100,
  "idempotency_key": "demo-1"
}
```

## 文档

- 总览 API：[`../../docs/task_service/API.md`](../../docs/task_service/API.md)（含 C++ 说明）
- 版本：[`../../docs/task_service/CHANGELOG.md`](../../docs/task_service/CHANGELOG.md)