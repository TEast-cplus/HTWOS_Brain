# Task Service 版本履历

本文档记录 `services/task_service` 相对 RobotOS 六组核心契约及 HTWOS Brain 架构设计的变更。

格式遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.0.0/)，版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

---

## [0.3.3] - 2026-12-09

### 变更

- **Task 契约**：`taskToContractJson` 在 **202 创建响应**、列表项、`GET .../status` 中始终含顶层 **`goal`**、`input`、`source`、`constraints`（不再只有 `task_id`/`state`）。
- `POST /v1/tasks` 增加 **「HTTP 收到创建任务请求」** 日志（`goal` + `body_len`）。

## [0.3.2] - 2026-12-09

### 修复

- `parseCreateRequest`：缺失或非对象的 `source` / `input` 不再抛异常；`POST /v1/tasks` 捕获异常并返回 `E-TASK-0598`。
- Gateway 代理：`GET /v1/tasks/{id}/status` 正确回写 JSON 体（避免空响应）。

### 变更

- HTTP 编排默认调 P02 **`POST /v1/agent/start`**（非 legacy `/v1/intelligence/plan`）；规划失败 / 重试走 `RequestReplan`。
- Task 事件经 **M0 Event Bus**（`HTWOS_EVENT_BUS_URL`）；Gateway `POST /v1/tasks` 为推荐创建入口。
- 技能执行链日志：`trace_id` → `step_id` → `skill_name` → `instance_id`（时序图 01/02 排障）。
- **任务可读性**：`traceLog` / EventBus payload 增加 **`goal`**（`input.content`）及 `channel` / `user_id` / `deadline_ms`；编排向 Skill 传入 `_task_goal`。

### 文档

- 时序图 01 联调见 [`docs/integration/SEQ01_GATEWAY_FLOW.md`](../integration/SEQ01_GATEWAY_FLOW.md)。

---

## [0.3.1] - 2026-12-08

### 新增

- HTTP 冒烟脚本 [`services/task_service_cpp/scripts/smoke_api.ps1`](../../services/task_service_cpp/scripts/smoke_api.ps1)：覆盖健康检查、CRUD、plan/cancel/pause/safety、幂等与契约创建等 **18** 项；支持自动发现 `build/task_service_cpp.exe` 并启动。
- 共享可观测组件：`htwos/common/http_access_log.hpp`（请求/响应分行）、`htwos/common/trace_file_sink.hpp`（仓库级 `logs/` 落盘）。

### 修复

- `GET /v1/tasks/{id}/status`：无 `failure` 时 JSON 序列化导致进程退出。
- `GET /v1/tasks` 列表：`httplib` 查询参数误用默认值参数（`limit`/`offset`）。
- `reportSafetyIncident`：`FailureInfo` 使用 `detail` 字段（非 `message`/`details`）。
- Windows MinGW：`-std=c++20` 与 `-lws2_32` 链接；MSVC `/utf-8` 通过 `HtwosUtf8.cmake`。

### 变更

- 路由注册末尾 `attachHttpAccessLogger("SVC-任务")`：每请求 **HTTP请求 + HTTP响应** 两行，与调度器 **内部** 日志区分。
- `TaskScheduler` 业务日志键顺序统一为 `trace_id` → `task_id` → `robot_id` → 其它。
- 进程入口 `initServiceFileLogging("task_service_cpp")`；日志目录见 [`logs/README.md`](../../logs/README.md)。

### 文档

- [`docs/observability/TRACE_LOG.md`](../observability/TRACE_LOG.md) 增补类别、HTTP 字段顺序与文件落盘说明。

---

## [0.3.0] - 2026-12-07

### 新增

- **PDF 主流程编排** `orchestrator.cpp`：`HTWOS_TASK_EXECUTOR=http` 时对接 P02 规划、P03 Skill 实例、P08 Action Chunk 校验。
- 无 `steps` 提交自动 `UNDERSTANDING` → `PLANNING` → `fetchPlan` → `READY` → 按 DAG 执行；失败可走 `REPLANNING`（`max_retry`）。
- `skill_id` 契约别名（如 `scene.capture` → `observe_scene`）。
- 联调 **IT-11 / IT-12**（见 `docs/integration/TEST_SCOPE.md`）。

### 变更

- 默认单测注入 `StubTaskOrchestrator`，保持无外部 HTTP 依赖；全栈通过 `plugins.manifest.json` 注入环境变量。

---

## [0.2.1] - 2026-12-07

### 新增

- Task 服务作为网关上游（`TASK_SERVICE_BASE_URL`）；联调用例 **IT-05**。
- 插件 `task` 见 [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)。

---

## [0.2.0] - 2026-12-07

### 新增

- **C++20 实现** `services/task_service_cpp/`（cpp-httplib + nlohmann/json）。
- 代码按 `rules/hantewin-cpp-*` 规范：文件头、`m_` 成员、小驼峰方法、include guard、`.clang-format` + `scripts/format.ps1`。
- 对齐《Robot OS V1.0 核心契约设计规范》§1.3 **14 态**状态机、`task_id` 格式 `t-yyMMdd-xxxxxx`、`POST /v1/tasks` **202 Accepted** 与 `links` 自描述。
- Legacy 兼容层：识别 `goal`/`steps` 请求，与 Python MVP 用例语义对齐（`COMPLETED` 等别名）。
- GoogleTest：`tests/test_scheduler.cpp`（6 项调度/超时）、`tests/test_http_api.cpp`（HTTP 冒烟）。

### 说明

- Python 参考实现保留在 `services/task_service/`（快速迭代与 pytest 100% 归档）。
- C++ 为端侧/Runtime 目标语言，默认端口 **8089**。

---

## [0.1.0] - 2026-12-07

### 新增

- 初始交付 **Task 契约组** HTTP 服务（FastAPI），Base Path `/v1`。
- 接口能力：
  - `POST /v1/tasks` — 提交任务（`SubmitTask`），支持幂等键、无步骤进入 `PLANNING`。
  - `GET /v1/tasks/{task_id}` — 任务详情。
  - `GET /v1/tasks/{task_id}/status` — 轻量状态查询。
  - `GET /v1/tasks` — 列表与过滤。
  - `POST /v1/tasks/{task_id}/cancel` — 取消任务。
  - `POST /v1/tasks/{task_id}/plan` — Agent 附加执行计划（DAG）。
  - `POST /v1/tasks/{task_id}/pause` · `POST .../resume` — 暂停/恢复。
  - `GET /v1/tasks/{task_id}/events` — 任务生命周期事件。
  - `GET /v1/health` — 健康检查。
- 任务状态机与 MVP §16.2 对齐（含 `PLANNING` · `TIMED_OUT` · `REJECTED` 等）。
- 单机器人任务互斥调度（首期策略）。
- 统一错误信封与 `X-Trace-Id` / `X-Request-Id` 追踪头。
- 接口文档：`docs/task_service/API.md`。
- 功能测试 11 例，通过率 **100%**（见 `TEST_SCOPE_AND_ACCEPTANCE.md`）。

### 说明（契约对齐）

| 变更项 | 对齐来源 |
|--------|----------|
| Task 结构与 TaskStep | 《Robot AI Runtime 详细设计与 MVP 实施规范》§6.2 |
| 状态机 | 同文档 §6.3、§16.2 |
| 事件名 `task.*` | 同文档 §15.3 |
| Task 与 Agent 边界 | Agent 仅通过 `/plan` 注入 steps，不直接改状态 |
| 与 Skill 关系 | `skill_id` 引用能力 ID，执行由后续 Skill Runtime 对接 |

### 已知限制（计划在后续版本处理）

- 存储为**进程内内存**，重启丢失；未接 MQTT/HTTPS 上云。
- MVP 调度在校验通过后**模拟完成**，未调用真实 Skill Runtime。
- Safety Policy Gate 未接入，非法 Skill 仅做 DAG 结构校验。
- gRPC/Protobuf 传输层未实现（架构建议项，HTTP 为首期 Gateway）。

### 文档

- 新增 `docs/task_service/API.md`（整合接口说明）。
- 新增 `docs/task_service/TEST_SCOPE_AND_ACCEPTANCE.md`（测试范围与验收）。
- 新增 `docs/task_service/CHANGELOG.md`（本文件）。

---

## [未发布] 规划摘要

| 版本 | 目标 |
|------|------|
| 0.2.0 | Skill Runtime 回调、步骤级状态、真实 `VERIFYING` |
| 0.3.0 | Safety Policy 前置校验、持久化存储 |
| 0.4.0 | gRPC 契约与 Event Bus/MQTT 对接 |