# Robot OS V1.0 联调栈版本履历

格式：[Keep a Changelog](https://keepachangelog.com/zh-CN/1.0.0/)。

## [1.1.0] - 2026-12-11

### 修复

- **P01 Gateway 1.0.6-cpp**：`GET /v1/tasks`（任务列表）代理崩溃导致网关掉线；修复后需重新编译 gateway 并 `./htwos.sh stop && ./htwos.sh start`。`smoke_seq01` 要求 gateway `version=1.0.6-cpp`。

## [1.0.9] - 2026-12-10

### 新增

- **`./htwos.sh cloud-console`**：启动云端任务监控（FastAPI `:8200`，见 `services/cloud_console/`）；浏览器打开任务列表与仪表盘，支持演示 JSON 与 `POST /v1/monitor/tasks` 经 Gateway 提交任务。
- `start_cloud_console.sh`：自动 venv / `pip install`，打印访问 URL；`HTWOS_CLOUD_CONSOLE_PORT` 可改端口。

## [1.0.8] - 2026-12-09

### 变更

- 时序图 01 可观测性：全链路日志与 M0 事件 payload 突出 **`goal` / `task_goal`**；`seq01_trace_logs.sh` / `m0_events_detail.sh` 摘要用户任务文本；见 `设计思路.md`「V1 可观测性」。

## [1.0.7] - 2026-12-09

### 新增

- **`./htwos.sh task-show <task_id>`**、**`./htwos.sh seq01-logs`**：时序图 01 任务详情与多服务关键日志摘要（见 `SEQ01_GATEWAY_FLOW.md` §3.3）。

### 修复

- **时序图 02 / IT-13**：Skill→Capability Invoke 使用 **`caller_id=skill.executor`**、`skill_instance_id` 传实例 ID，修复路由权限 `E-CAP-1004`。
- Skill 收到 Capability 错误时统一 **`E-SKILL-0522`**，避免未注册错误码导致 `skill_service` **terminate**（`test-seq02` 轮询 `connection reset`）。

## [1.0.6] - 2026-12-09

### 新增

- [`SEQ01_GATEWAY_FLOW.md`](./SEQ01_GATEWAY_FLOW.md)：时序图 01 与 V1 HTTP 实现对照、Gateway 验收步骤与日志检查表。
- **`smoke_seq01.sh`**：每次运行唯一 `idempotency_key`；验收 P02 Agent 状态；断言 `gateway.log` / `task.log` / `intelligence.log` 含 `StartAgent` / `SubmitTaskGraph`。

### 修复

- **Task** `POST /v1/tasks`：解析/提交异常导致 HTTP 500 空体；**Gateway** 用 `set_content` 回写上游、代理 `GET /v1/tasks/*/status`。
- P02 `/v1/intelligence/plan`：无 `task_id` 时有 `trace_id` 则走 `StartAgent`（Gateway 全链仍应使用 `POST /v1/tasks`）。

## [1.0.5] - 2026-12-09

### 新增

- **时序图 02**：Skill 发布 `skill.accepted/progress/completed`；Capability `Invoke` 打链路日志并发布 `capability.*` / `provider.*`；M0 **`GET /v1/execution-chain?trace_id=`**。
- P04 **`GET /v1/invocations?trace_id=`**、**`provider_bridge`**（`HTWOS_PROVIDER_URL`）；Provider 种子补 `camera_provider` / `vision_provider` / `localization_provider`。
- **`smoke_seq02.sh`** / **`htwos.sh test-seq02`**。

## [1.0.4] - 2026-12-09

### 新增

- 独立进程 **`event_bus_service_cpp` (8098)**、**`context_service_cpp` (8096)**、**`memory_service_cpp` (8094)**，已写入 `plugins.manifest.json` 与启动拓扑。
- Task / P02 通过 **`HTWOS_EVENT_BUS_URL`** 向 M0 发布事件；P02 通过 **`HTWOS_CONTEXT_SERVICE_URL`** / **`HTWOS_MEMORY_SERVICE_URL`** 调用 CM/MM。
- Model：**`intent.understand.v1`** 使用 `IntentInferencer` + `data/models/intent.understand.v1.weights.json`（`engine=intent_v1`）。
- **`smoke_seq01.sh`** 扩展：M0/CM/MM 健康检查、意图 infer、M0 事件与上下文检索。

## [1.0.3] - 2026-12-08

### 新增

- **Linux RCU 一键编译**：`htwos.sh`、`scripts/integration/build_stack.sh`（`rk3588` / `rdks100` / `rdks600`）。
- **`deployment/rcu_profiles.json`**、**`cmake/toolchains/`**（本机 + `aarch64-linux-gnu` 交叉）。
- **`scripts/integration/manifest_util.py`**：清单解析、RCU 产物路径、`--stage` 打包。
- 文档 [`docs/development/BUILD_ARM_RCU.md`](../development/BUILD_ARM_RCU.md)。

## [1.0.2] - 2026-12-08

### 新增

- 仓库根 **`htwos.ps1` / `htwos.cmd`**：`run`（编译+启动）、`build`、`start`、`stop`、`status`。
- **`deployment/htwos.modules.conf`**：类 FreeSWITCH autoload；与 `plugins.manifest.json` merge，CLI `-Load`/`-NoLoad`/`-Only` 覆盖。
- manifest 增加 **`cmake_project`**；`build_stack.ps1` 不再硬编码工程列表。

## [1.0.1] - 2026-12-07

### 新增

- **IT-11～IT-16**：Task/Gateway 全链、Skill→Capability、**Action 时效/急停恢复**。
- 集成脚本：`http_json` 可配置超时；共享 `e2e_task_body` / `wait_task_succeeded`。

## [1.0.0] - 2026-12-07

### 新增

- **可拔插清单** [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)（PLUG-001～003）。
- **联调脚本** `scripts/integration/`：`build_stack.ps1`、`start_stack.ps1`（P09 优先 + 拓扑启动）、`stop_stack.ps1`、`run_integration_tests.ps1`。
- **集成测试** `tests/integration/ros_v1_stack_test.py`（IT-01～IT-10）；报告输出 `deployment/runtime/integration_report.json`。
- **规范** [`docs/standards/PLUGGABLE_DEVELOPMENT.md`](../standards/PLUGGABLE_DEVELOPMENT.md)。

### 说明

- 插件二进制路径支持 `executable_candidates` 与环境变量覆盖；`optional: true` 的插件缺失时可跳过启动。
- 正式验收前须在目标板执行一次全栈并更新 [`TEST_SCOPE.md`](./TEST_SCOPE.md) 执行记录。