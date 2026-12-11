# HTWOS Robot OS — HTTP 接口整合文档

| 属性 | 内容 |
| --- | --- |
| 文档版本 | 1.0.0 |
| 整合日期 | 2026-12-07 |
| 规范依据 | HTW-ROS-STD-001、《Robot OS V1.0 核心契约设计规范》、[`docs/architecture/system-baseline-v1.0.md`](architecture/system-baseline-v1.0.md) |
| 端口清单 | [`deployment/ros_v1_ports.json`](../deployment/ros_v1_ports.json) |
| 用途 | **单文档查阅**全栈 REST 入口、横切约定与联调映射；**字段级细节以各服务原文为准** |

> **原文保留策略：** 本文件为索引与摘要整合，**不替代**下列分册。变更接口时请同步更新对应分册，再视需要修订本节。

---

## 1. 分册原文索引

| 服务 | 进程 | 权威接口文档 |
| --- | --- | --- |
| Gateway | P01 | [`docs/gateway_service/API.md`](gateway_service/API.md) |
| Intelligence | P02 | *（见本文 §8；实现 `services/intelligence_service_cpp`）* |
| Skill Runtime | P03 | [`services/skill_service/docs/API.md`](../services/skill_service/docs/API.md) |
| Capability | P04 | [`docs/capability_service/API.md`](capability_service/API.md) |
| Model Runtime | P05 | [`docs/model_runtime/API.md`](model_runtime/API.md) |
| Communication | P06 | *（见本文 §10.1）* |
| Data | P07 | *（见本文 §10.2）* |
| Control / Safety / Action | P08 | [`docs/control_service/API.md`](control_service/API.md) |
| Platform | P09 | [`docs/platform_service/API.md`](platform_service/API.md) |
| Task Service | — | [`docs/task_service/API.md`](task_service/API.md) |
| Provider / HAL | — | [`services/provider_service/docs/API.md`](../services/provider_service/docs/API.md) |

**契约索引：** [`interfaces/contracts/README.md`](../interfaces/contracts/README.md)（含 [`action-contract.md`](../interfaces/contracts/action-contract.md)、[`safety-contract.md`](../interfaces/contracts/safety-contract.md)）

**联调范围：** [`docs/integration/TEST_SCOPE.md`](integration/TEST_SCOPE.md)

---

## 2. 逻辑服务与默认 Base URL

| 键名（`ros_v1_ports.json`） | 默认地址 | 进程 | 实现目录 |
| --- | --- | --- | --- |
| `robot-gateway` | http://127.0.0.1:8080 | P01 | `services/gateway_service_cpp` |
| `robot-intelligence` | http://127.0.0.1:8091 | P02 | `services/intelligence_service_cpp` |
| `robot-skill-runtime` | http://127.0.0.1:8301 | P03 | `services/skill_service/cxx` |
| `robot-capability` | http://127.0.0.1:8077 | P04 | `services/capability_service_cpp` |
| `model-runtime` | http://127.0.0.1:8092 | P05 | `services/model_runtime_cpp` |
| `robot-communication` | http://127.0.0.1:8093 | P06 | `services/communication_service_cpp` |
| `robot-data` | http://127.0.0.1:8097 | P07 | `services/data_service_cpp` |
| `robot-control` | http://127.0.0.1:8095 | P08 | `services/control_service_cpp` |
| `robot-platform` | http://127.0.0.1:8090 | P09 | `services/platform_service_cpp` |
| `task_service_cpp` | http://127.0.0.1:8089 | — | `services/task_service_cpp` |
| `provider_service` | http://127.0.0.1:8401 | — | `services/provider_service/cxx` |

**对外推荐入口：** 应用侧任务提交优先 **`robot-gateway`** `POST /v1/tasks`（IT-05、IT-14）；Task 直连用于编排与集成测试。

---

## 3. 端到端主路径（V1.0 运行时）

```
Client
  → P01 Gateway POST/GET /v1/tasks
  → Task Service（8089）调度
  → P02 POST /v1/intelligence/plan（无 steps 时）
  → P03 POST /v1/skills/{name}/instances
  → P04 POST /v1/capabilities/{id}/invoke（Skill 内 HTWOS_CAPABILITY_URL）
  → P08 POST /v1/actions/chunks/validate（Task 编排器）
  → SUCCEEDED / FAILED / REPLANNING
```

编排环境变量（Task 插件）：`HTWOS_TASK_EXECUTOR=http`，`HTWOS_INTELLIGENCE_URL`，`HTWOS_SKILL_URL`，`HTWOS_CONTROL_URL`（见 [`deployment/plugins.manifest.json`](../deployment/plugins.manifest.json)）。

---

## 4. 横切约定

### 4.1 公共请求头

| Header | 适用 | 说明 |
| --- | --- | --- |
| `X-Trace-Id` | Task、Gateway | 分布式追踪；Gateway 可自 Body `trace_id` 补全 |
| `X-Request-Id` | Task | 请求关联 |
| `X-Auth-Scope` | Skill、Provider | 逗号分隔权限（见各服务分册 §权限） |
| `Content-Type` | 写操作 | `application/json` |

### 4.2 错误域（摘录）

| domain | 服务 | 文档 |
| --- | --- | --- |
| `TASK` / Task 码 | Task | [`task_service/API.md`](task_service/API.md) |
| `SAF` / `E-SAF-*` | Control | [`control_service/API.md`](control_service/API.md) |
| `CAP` / `E-CAP-*` | Capability | [`capability_service/API.md`](capability_service/API.md) |
| Skill `E-SKILL-*` | Skill | [`skill_service/docs/API.md`](../services/skill_service/docs/API.md) |
| `E-GW-*` | Gateway | [`gateway_service/API.md`](gateway_service/API.md) |

### 4.3 链路日志（毫秒、中文）

统一格式与埋点说明：[`docs/observability/TRACE_LOG.md`](observability/TRACE_LOG.md)  
实现：`interfaces/cpp/include/htwos/common/trace_log.hpp`，输出至 **stderr**。

```text
[2026-12-08 08:41:23.456] | INFO | P01网关 | 入口 | 已代理创建任务到 Task 服务 | trace_id=... http_status=202
```

环境变量：`HTWOS_LOG_LEVEL` = `DEBUG` | `INFO`（默认）| `WARN` | `ERROR`。

### 4.4 关键环境变量

| 变量 | 服务 | 说明 |
| --- | --- | --- |
| `TASK_SERVICE_BASE_URL` | Gateway | Task 上游，默认 `http://127.0.0.1:8089` |
| `GATEWAY_TASK_PROXY_READ_TIMEOUT_SEC` | Gateway | Task POST 代理读超时，默认 120 |
| `HTWOS_TASK_EXECUTOR` | Task | `http` / `stub` |
| `HTWOS_INTELLIGENCE_URL` | Task | P02 基址 |
| `HTWOS_SKILL_URL` | Task | P03 基址 |
| `HTWOS_CONTROL_URL` | Task | P08 基址 |
| `HTWOS_CAPABILITY_URL` | Skill | P04 基址 |
| `HTWOS_SKILL_MANIFEST_DIR` | Skill | Manifest 目录 |
| `CAPABILITY_HTTP_PORT` | Capability | 默认 8077 |
| `HTWOS_PROCESSES_DIR` | Platform | 进程 Manifest 目录 |

---

## 5. P01 Gateway（契约 `gateway@1.0.0`）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P01` |
| GET | `/v1/runtime/health` | 运行时健康 |
| POST | `/v1/tasks` | 代理至 Task Service |
| GET | `/v1/tasks/{task_id}` | 代理查询 |

**详见：** [`gateway_service/API.md`](gateway_service/API.md)

---

## 6. Task Service（契约 Task §1.x，C++ 端口 8089）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | 存活 |
| POST | `/v1/tasks` | 提交任务（契约 JSON 或 Legacy `goal`/`steps`） |
| GET | `/v1/tasks` | 列表（`robot_id`、`state`、`limit`） |
| GET | `/v1/tasks/{task_id}` | 详情（含 `state`、`steps`） |
| GET | `/v1/tasks/{task_id}/status` | 状态摘要 |
| POST | `/v1/tasks/{task_id}/cancel` | 取消 |
| POST | `/v1/tasks/{task_id}/pause` | 暂停 |
| POST | `/v1/tasks/{task_id}/resume` | 恢复 |
| POST | `/v1/tasks/{task_id}/safety_incident` | L3 安全事件；M1 权威迁态至 `INTERRUPTED`（body 可选 `incident_ref`、`reason`） |
| POST | `/v1/tasks/{task_id}/plan` | Agent/Intelligence 附加 DAG |
| GET | `/v1/tasks/{task_id}/events` | 任务事件 |

**状态机（权威态 + 扩展）：** `CREATED` … `REJECTED`、`INTERRUPTED`（设计思路 图05 L3；见分册 §2.1）。Legacy：`COMPLETED`→`SUCCEEDED`。

**详见：** [`task_service/API.md`](task_service/API.md)

---

## 7. P03 Skill Runtime（契约 Skill §2.6）

| 方法 | 路径 | 权限（摘要） |
| --- | --- | --- |
| GET | `/v1/health` | — |
| GET | `/v1/skills` | `app.skill.read` |
| GET | `/v1/skills/{skill_name}` | Manifest |
| POST | `/v1/skills/{skill_name}/instances` | `dev.skill.invoke` → 202 |
| GET | `/v1/skills/instances/{instance_id}` | 读实例状态 |
| POST | `/v1/skills/instances/{instance_id}/cancel` | `app.skill.control` |

**技能名与 Task `skill_id` 别名（编排器）：** `scene.capture`→`observe_scene`，`navigation.move_to`→`navigate_to` 等。

**详见：** [`services/skill_service/docs/API.md`](../services/skill_service/docs/API.md)

---

## 8. P02 Intelligence（契约 `intelligence@1.0.0`）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P02` |
| POST | `/v1/intelligence/plan` | 意图 → Task Graph `steps[]` |

**请求体（摘要）：** `robot_id`、`input.{type,content}` 或 `goal`；**响应：** `success`、`plan_id`、`strategy_route`、`steps[{step_id, skill_id, dependencies}]`。

导航/抓取关键词会扩展 `navigate_to`、`grasp_object` 步骤（实现 `plan_builder.cpp`）。

---

## 9. P04 Capability（契约 `capability@1.0.0`）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | 兼 `/v1/runtime/health` |
| GET | `/v1/capabilities` | 发现/过滤 |
| GET | `/v1/capabilities/{id}` | Manifest |
| POST | `/v1/capabilities` | 注册 Manifest |
| POST | `/v1/capabilities/{id}/route` | 路由决策 |
| POST | `/v1/capabilities/{id}/invoke` | 调用（body：`caller_id`、`input`） |
| POST | `/v1/capabilities/{id}/health` | Provider 健康上报 |
| GET | `/v1/invocations/{id}` | 异步句柄查询 |
| POST | `/v1/invocations/{id}/cancel` | 取消调用 |

**详见：** [`capability_service/API.md`](capability_service/API.md)

---

## 10. P05 Model Runtime（契约 Model §15.5）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | — |
| GET | `/v1/models` | 含 `load_state` |
| POST | `/v1/models/register` | 注册 |
| POST | `/v1/models/{id}/load` | 加载 |
| POST | `/v1/models/{id}/infer` | 推理 MVP |

**详见：** [`model_runtime/API.md`](model_runtime/API.md)

---

## 11. P08 Control — Action & Safety

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P08`，`contract=safety@1.0.0` |
| GET | `/v1/safety/state` | `normal` / `limited` / `emergency_stop` |
| POST | `/v1/safety/emergency_stop` | 软件急停 |
| POST | `/v1/safety/limited` | 限速模式 |
| POST | `/v1/safety/recover` | `{"safety_state":"normal"}` 等 |
| POST | `/v1/actions/chunks/adapt` | Action Adapter |
| POST | `/v1/actions/chunks/validate` | Safety 校验（可嵌套 `chunk` + `validation_context`） |
| POST | `/v1/actions/arbitrate` | 多路 Action 候选仲裁（body：`candidates[]`，含 `priority`、`stop_request`） |

**Action Chunk 字段（摘要）：** `coordinate_frame`、`validity_duration_ms`、`issued_at.monotonic_ns`、`target_state` — [`interfaces/contracts/action-contract.md`](../interfaces/contracts/action-contract.md)

**详见：** [`control_service/API.md`](control_service/API.md)

---

## 12. P09 Platform

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P09` |
| GET | `/v1/processes` | 进程 Manifest 列表 |
| GET | `/v1/processes/{id}` | 单条 Manifest |
| GET | `/v1/processes/health/all` | 聚合健康探测 |
| GET | `/v1/metrics/system` | 资源指标占位 |

**详见：** [`platform_service/API.md`](platform_service/API.md)

---

## 13. Provider Service & HAL（可选插件，8401）

| 域 | 方法 | 路径（摘要） |
| --- | --- | --- |
| 健康 | GET | `/v1/health` |
| Provider | GET/POST | `/v1/providers`、`/v1/providers/{id}`、`.../activate|drain|shutdown` |
| 租约 | POST | `/v1/leases`、`/v1/leases/{id}/renew` |
| 同步调用 | POST | `/v1/providers/{id}/invoke/sync` |
| Body | GET | `/v1/bodies`、`/v1/bodies/{body_id}` |
| HAL | GET/POST | `/v1/hal/devices`、`.../channels/{id}/read|write` |

**详见：** [`services/provider_service/docs/API.md`](../services/provider_service/docs/API.md)

---

## 14. 可选进程 MVP（P06 / P07）

### 14.1 Communication（P06）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P06` |
| GET | `/v1/communication/links` | 链路占位 |

### 14.2 Data（P07）

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P07` |
| POST | `/v1/records/events` | 写入事件 |
| GET | `/v1/records/events` | 查询事件 |

---

## 15. 联调用例 ↔ 接口映射

| 用例 | 验证要点 |
| --- | --- |
| IT-04 | Gateway `/v1/health` |
| IT-05 | Gateway `POST /v1/tasks` |
| IT-06 | Control `POST .../chunks/validate` |
| IT-07 | Model `GET /v1/models` |
| IT-08 | Capability `/v1/health` |
| IT-10 | Skill `/v1/health` |
| IT-11 | Task 直连：无 steps 编排至 `SUCCEEDED` |
| IT-12 | Intelligence `POST .../plan` 导航 DAG |
| IT-13 | Skill `observe_scene` + Capability |
| IT-14 | Gateway 全链 E2E |
| IT-15 | Control 陈旧 Chunk `E-SAF-0008` |
| IT-16 | 急停 / recover |

**脚本：** `tests/integration/ros_v1_stack_test.py` · **范围：** [`integration/TEST_SCOPE.md`](integration/TEST_SCOPE.md)

---

## 16. 文档维护

1. 接口变更：先改对应 **分册 `API.md`** 与服务 `CHANGELOG.md`。  
2. 再更新本文 **§5～§14 表格** 与 **§15 联调映射**（若涉及）。  
3. 公共 Contract 变更：更新 `interfaces/contracts/` 并走 ADR（见 [`AGENTS.md`](../AGENTS.md)）。