# Capability Service 版本履历

格式遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.0.0/)，版本号遵循语义化版本。

## [0.2.2] - 2026-12-09

### 新增

- **`provider_bridge`**：`HTWOS_PROVIDER_URL` 时租约 + `invoke/sync`；失败降级 mock 并发布 `provider.invoke.failed`。
- **`GET /v1/invocations?trace_id=`** / `caller_id`；Invoke 响应含 `trace_id`。
- Invoke 链路：**M0** 事件 `capability.invoke.*`、[`trace_log`](../observability/TRACE_LOG.md)（`P04能力`）。
- `InvokeRequest.skill_instance_id`：权限用 `caller_id`（默认 `skill.executor`），可观测用实例 ID。

### 变更

- manifest：**depends_on** `provider` + `event_bus`；环境 `HTWOS_PROVIDER_URL` / `HTWOS_EVENT_BUS_URL`。

## [0.2.1] - 2026-12-07

### 新增

- 插件 `capability`（P04）纳入联调栈；集成用例 **IT-08**。
- 可拔插开发与全栈测试：[`docs/integration/`](../integration/)。

## [0.2.0] - 2026-12-07

### 新增

- 对齐《Robot OS V1.0 核心契约》**§3 Capability**：12 项冻结能力、Manifest 扩展字段、`E-CAP-*` 错误体、`POST …/route` 六步路由 MVP。
- C++ 模块 `errors.cpp`、`router.cpp`；测试 `test_contract.cpp`（AC-C-01～04 子集）。
- 接口文档 / 测试范围按 §3.8 更新；**C++ 为契约主实现**（`0.2.0-cpp`）。

## [0.1.1] - 2026-12-07

### 新增

- **C++20 实现** `services/capability_service_cpp`：与 Python 版相同的 REST 路径与 JSON 语义。
- C++ 对齐 `rules/hantewin-cpp-*`：文件头、include guard、小驼峰 API、`m_` 成员、Doxygen、`.clang-format`、`scripts/format.ps1`。
- 核心模块：`htwos::capability::CapabilityStore`、`http_server`（cpp-httplib）、`nlohmann/json` 编解码。
- 自动化测试：`capability_service_tests`（doctest，Store + HTTP 集成）。
- 构建：CMake FetchContent 拉取依赖；环境变量 `CAPABILITY_HTTP_PORT` 配置监听端口。

### 说明

- C++ 版响应字段 `version` 为 `0.1.0-cpp`（`RuntimeHealth`），其余 API 与 Python 0.1.0 对齐。
- 契约正文以 `docs/_contract_extract.txt` 第三章为设计依据；首批 12 项能力清单与六步路由为后续迭代。

## [0.1.0] - 2026-12-07

### 新增

- 初始实现 `capability_service`（Python / FastAPI），对齐 HTWOS **G7 Robot Capability** 与架构文档 **Capability API** 五接口：
  - `ListCapabilities` → `GET /v1/capabilities`
  - `GetCapability` → `GET /v1/capabilities/{id}`
  - `Invoke` → `POST /v1/capabilities/{id}/invoke`
  - `GetInvocation` → `GET /v1/invocations/{id}`
  - `CancelInvocation` → `POST /v1/invocations/{id}/cancel`
- 增补 **Runtime Health**：`GET /v1/runtime/health`。
- Provider MVP：**RegisterCapability**、**UpdateHealth**。
- 领域模型：`CapabilityManifest`（含 `suspend_points` / `max_uninterruptible_ms` / `abort_safe_pose`）、调用降级字段 `capability_level` / `degraded_reason`。
- 内置 4 类机器人能力种子数据（导航、抓取、语音、场景理解）。
- 统一错误码：`CAPABILITY_NOT_FOUND`、`INVALID_INPUT`、`PERMISSION_DENIED`、`CAPABILITY_UNHEALTHY` 等。
- 接口文档 [`API.md`](./API.md)、测试范围 [`TEST_SCOPE.md`](./TEST_SCOPE.md)。
- 功能测试套件 `services/capability_service/tests/test_capability_api.py`（12 用例）。

### 已知限制

- 内存存储，进程重启后数据丢失。
- Invoke 为同步 Mock，未对接真实 Provider gRPC / Atlas。
- Policy Gate 为调用方 ID 硬编码权限表，非生产 IAM。
- `input_schema` 校验为 MVP 子集（required / 基础类型），非完整 JSON Schema 引擎。

### 契约依据

- `docs/HTWOS_AI_Stack_Architecture_V2.0.md` §16 Capability API、§15 G7。
- `docs/Robot AI Runtime 详细设计与 MVP 实施规范.md` §3.4 Capability Plugin / Skill Manifest。
- `docs/RobotOS六组核心契约设计规范.doc`：当前环境为 WPS 复合二进制，未能自动解析正文；后续解析后如有差异以契约委员会裁定为准并在此履历修订。