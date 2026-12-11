# Task Service 接口文档

**服务名称：** `task_service`  
**契约归属：** RobotOS 六组核心契约 — **Task 契约组**（与 Agent / Skill / Model / Device / Safety 组通过统一信封与 Trace 关联）  
**规范依据：**

- `docs/RobotOS六组核心契约设计规范.doc`（Task 组语义；文档为 WPS 专有条件，字段与状态机与下述实现对齐）
- `docs/Robot AI Runtime 详细设计与 MVP 实施规范.md` §6 Task Scheduler、§16.2 Task State、§15.3 任务事件
- `docs/HTWOS_AI_Stack_Architecture_V2.0.md` §5.2 Task & Session Manager

**实现：**

| 语言 | 路径 | 端口 | 说明 |
|------|------|------|------|
| Python（参考/MVP） | `services/task_service` | 8088 | FastAPI + OpenAPI `/v1/docs` |
| **C++20（契约权威）** | `services/task_service_cpp` | 8089 | §1.3 十四态 + 契约 JSON；兼容 `goal`/`steps` |

**Base URL：** `http://{host}:{port}/v1`

---

## 1. 六组契约统一约定

### 1.1 公共请求头

| Header | 必填 | 说明 |
|--------|------|------|
| `X-Trace-Id` | 否 | 分布式追踪 ID；缺失时服务端生成 |
| `X-Request-Id` | 否 | 幂等追踪请求 ID；缺失时服务端生成 |
| `Content-Type` | 是（Body） | `application/json` |

### 1.2 成功响应信封

```json
{
  "success": true,
  "...": "业务字段"
}
```

### 1.3 错误响应信封

```json
{
  "success": false,
  "error": {
    "code": "TASK_NOT_FOUND",
    "message": "human readable",
    "details": {}
  },
  "trace_id": "trace-001",
  "request_id": "req-001"
}
```

### 1.4 与其他契约组关系

| 契约组 | 与 Task Service 协作方式 |
|--------|--------------------------|
| **Agent** | 提交无 `steps` 的任务进入 `PLANNING`；通过 `POST /tasks/{id}/plan` 附加 DAG |
| **Skill** | `TaskStep.skill_id` 引用 Skill 契约能力 ID（如 `scene.capture`） |
| **Safety** | 越权/非法 Skill 在后续版本由 Policy Gate 置 `REJECTED`（MVP 仅校验 DAG） |
| **Model / Device** | 不直接暴露；由 Skill 执行层消费 |
| **可观测** | `GET /tasks/{id}/events` 输出 `task.*` 事件，字段对齐 §15.3 |

---

## 2. 领域对象

### 2.1 Task 状态机

**C++ / 契约权威（14 态，§1.3）：**  
`CREATED` · `VALIDATING` · `ACCEPTED` · `UNDERSTANDING` · `PLANNING` · `READY` · `RUNNING` · `PAUSED` · `REPLANNING` · `CANCELING` · `SUCCEEDED` · `FAILED` · `CANCELED` · `REJECTED`  

**Python MVP（§16.2，Legacy 别名）：**  
`COMPLETED`→`SUCCEEDED`，`CANCELLED`→`CANCELED`，`TIMED_OUT`→`FAILED`+`E-TASK-0402`

### 2.2 TaskStep

| 字段 | 类型 | 说明 |
|------|------|------|
| `step_id` | string | 步骤唯一 ID |
| `skill_id` | string | Skill 契约能力标识 |
| `parameters` | object | Skill 输入参数 |
| `dependencies` | string[] | 依赖的 `step_id` 列表 |
| `timeout_ms` | int | 步骤超时（毫秒） |
| `retry_policy` | object | `max_attempts`, `backoff_ms` |
| `failure_policy` | enum | `stop_and_report` / `retry_then_fail` / `continue` |

### 2.3 TaskPriority

`P0`（安全）～ `P4`（后台）；首期调度为**单机器人互斥** + 优先级队列预留。

---

## 3. HTTP 接口清单

### 3.1 健康检查

| 方法 | 路径 | 说明 |
|------|------|------|
| GET | `/v1/health` | 服务存活与版本 |

**响应示例：**

```json
{
  "service": "task_service",
  "version": "0.1.0",
  "status": "ok"
}
```

---

### 3.2 提交任务 `SubmitTask`

| 方法 | 路径 |
|------|------|
| POST | `/v1/tasks` |

**请求体 `TaskSubmitRequest`：**

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `goal` | string | 是 | 任务目标描述 |
| `robot_id` | string | 是 | 机器人 ID |
| `session_id` | string | 否 | 会话 ID |
| `plan_id` | string | 否 | Agent 计划 ID |
| `priority` | enum | 否 | 默认 `P2` |
| `deadline_ms` | int | 否 | 从创建起的总期限（毫秒） |
| `steps` | TaskStep[] | 否 | 为空则进入 `PLANNING` 等待 Agent |
| `failure_policy` | enum | 否 | 任务级失败策略 |
| `idempotency_key` | string | 否 | 同 `robot_id` 下幂等 |
| `metadata` | object | 否 | 扩展元数据 |
| `dry_run` | bool | 否 | 仅校验，不调度 |

**响应：** `201 Created` · `TaskSubmitResponse`

```json
{
  "success": true,
  "task_id": "task-a1b2c3d4e5f6",
  "status": "COMPLETED",
  "trace_id": "trace-001",
  "request_id": "req-001"
}
```

**业务规则：**

- 带合法 `steps`：校验依赖 → 入队 → 执行（MVP 无真实 Skill 时自动 `COMPLETED`）。
- 无 `steps`：状态 `PLANNING`，待 Agent 调 `POST .../plan`。
- 依赖不存在：`REJECTED`，错误码 `TASK_VALIDATION_FAILED`。
- 相同 `idempotency_key` 返回同一 `task_id`。

---

### 3.3 查询任务详情

| 方法 | 路径 |
|------|------|
| GET | `/v1/tasks/{task_id}` |

**响应：** `TaskDetailResponse`（含完整 `TaskRecord`）

---

### 3.4 查询任务状态

| 方法 | 路径 |
|------|------|
| GET | `/v1/tasks/{task_id}/status` |

**响应：** `TaskStatusView`（`task_id`, `status`, `updated_at`, `message`）

---

### 3.5 任务列表

| 方法 | 路径 |
|------|------|
| GET | `/v1/tasks` |

**Query：**

| 参数 | 说明 |
|------|------|
| `robot_id` | 按机器人过滤 |
| `status` | 按状态过滤 |
| `limit` | 1–200，默认 50 |
| `offset` | 分页偏移 |

---

### 3.6 取消任务 `CancelTask`

| 方法 | 路径 |
|------|------|
| POST | `/v1/tasks/{task_id}/cancel` |

**请求体（可选）：** `{ "reason": "string" }`

| HTTP | 条件 |
|------|------|
| 200 | 取消成功 → `CANCELLED` |
| 409 | 终态或不可取消 → `TASK_NOT_CANCELABLE` |
| 404 | `TASK_NOT_FOUND` |

---

### 3.7 Agent 附加计划

| 方法 | 路径 |
|------|------|
| POST | `/v1/tasks/{task_id}/plan` |

**请求体：** `TaskPlanAttachRequest`（`plan_id`, `steps`）

用于 Agent 契约组在 `PLANNING` 阶段提交结构化 DAG。

---

### 3.8 暂停 / 恢复

| 方法 | 路径 | 说明 |
|------|------|------|
| POST | `/v1/tasks/{task_id}/pause` | 仅 `RUNNING` → `PAUSED` |
| POST | `/v1/tasks/{task_id}/resume` | 仅 `PAUSED` → `RUNNING` |

不可操作时返回 `409`（`TASK_NOT_PAUSABLE` / `TASK_NOT_RESUMABLE`）。

---

### 3.9 任务事件（可观测）

| 方法 | 路径 |
|------|------|
| GET | `/v1/tasks/{task_id}/events` |

**事件类型：** `task.created` · `task.started` · `task.completed` · `task.failed` · `task.cancelled`

事件 JSON 结构对齐 MVP §15.3（`event_id`, `event_type`, `robot_id`, `task_id`, `trace_id`, `timestamp`, `severity`, `payload`）。

---

## 4. 错误码

| code | HTTP | 说明 |
|------|------|------|
| `TASK_NOT_FOUND` | 404 | 任务不存在 |
| `TASK_NOT_CANCELABLE` | 409 | 当前状态不可取消 |
| `TASK_NOT_PAUSABLE` | 409 | 当前状态不可暂停 |
| `TASK_NOT_RESUMABLE` | 409 | 当前状态不可恢复 |
| `TASK_VALIDATION_FAILED` | — | 步骤/依赖校验失败（状态 `REJECTED`） |
| `TASK_DEADLINE_EXCEEDED` | — | 超时（状态 `TIMED_OUT`） |

---

## 5. 本地运行

**Python：**

```powershell
Set-Location e:\HTWOS_brain\services\task_service
py -3 -m pip install -r requirements.txt
py -3 -m uvicorn app.main:app --host 0.0.0.0 --port 8088
```

**C++：**

```powershell
Set-Location e:\HTWOS_brain\services\task_service_cpp
cmake -S . -B build
cmake --build build --config Release
.\build\Release\task_service_cpp.exe 8089
```

**示例：提交任务**

```bash
curl -s -X POST http://127.0.0.1:8088/v1/tasks ^
  -H "Content-Type: application/json" ^
  -H "X-Trace-Id: trace-demo" ^
  -d "{\"goal\":\"voice_scene_qa\",\"robot_id\":\"robot-001\",\"steps\":[{\"step_id\":\"s1\",\"skill_id\":\"scene.capture\"}]}"
```

---

## 6. 实现映射（代码）

| 契约能力 | 代码位置 |
|----------|----------|
| 组件 | Python | C++ |
|------|--------|-----|
| HTTP | `app/api/v1/tasks.py` | `src/http_api.cpp` |
| 调度 | `app/core/scheduler.py` | `src/scheduler.cpp` |
| 存储 | `app/core/task_store.py` | `src/task_store.cpp` |
| 类型/契约 | `app/models/` | `include/htwos/task_service/types.hpp` |