# HTWOS_Brain 总变更日志

各服务细节见其目录下 `CHANGELOG.md`；联调栈见 [`docs/integration/CHANGELOG.md`](integration/CHANGELOG.md)。

## [2026-12-11] 纯导航「带我去展厅」单步与 Done 文案

- **P02 Planner**：`goalImpliesNavigateOnly` / `normalizeNavigateOnlyPlan` — 误判 pick 时不再展开取物链与回用户导航；纯导航不 prepend `observe_scene`；地点解析含「展厅」等。
- **Prompt**：纯导航仅 1 步 `navigate_to`，`primary_intent=navigate`。
- **Cloud Console**：待执行序列结束行改为「结束 (Done)」，去掉重复的 `Done()`。

## [2026-12-11] P01 Gateway：GET /v1/tasks 导致进程退出

- **现象**：`deployment/runtime/logs/gateway.log` 中 `GET /v1/tasks?limit=…` 仅有入站、无出站，下一行即 `robot-gateway` 重启横幅；8080 无监听，云端控制台显示 Gateway 离线。
- **根因**：Task 列表/详情代理误回退为 httplib 同线程 **socket**，在 worker 线程下触发进程退出（1.0.5 文档要求 GET 走 curl，实现曾被改回 socket）。
- **修复**：`gateway_service_cpp` **1.0.6-cpp** — GET 默认 **`posix_spawn` + curl** 转发；`POST /v1/tasks` 仍临时文件流式转发。见 [`docs/gateway_service/CHANGELOG.md`](gateway_service/CHANGELOG.md)。
- **操作**：`./htwos.sh build-native --no-deps`（或编 gateway）后 `./htwos.sh stop && ./htwos.sh start`。

## [2026-12-11] Cloud Console 视觉与信息层次改版

- 设计令牌（间距/圆角/阴影/语义色）、Inter 字体；KPI 条、用户目标焦点卡、分区标题（执行实况 / 规划 / 事件）。
- 表格容器、状态 Pill、侧栏与按钮交互与过渡统一打磨。

## [2026-12-11] 放置任务四步规划（识别→抓取→导航→放置）

- **Prompt**：「把这个水杯放到厨房去」固定 4 步最小动作；note 写具体物体与「厨房柜台」。
- **P02 Planner**：`expanded_place_chain` 补全 recognize → grasp → navigate → place；持物导航不再被具身重排打乱。
- **P03**：`place_object` 的 `location_hint` 默认「厨房柜台」。

## [2026-12-11] Cloud Console 自测与功能修复

- **`tests/run_selfcheck.py`** / **`scripts/integration/test_cloud_console_selfcheck.sh`**：聚合、决策序号、静态资源、HTTP 冒烟（可选 E2E）。
- 修复：清空/隐藏列表后仍轮询旧 task dashboard；刷新反复自动选中首条；任务列表 XSS 转义；POST 嵌套 `detail.task_id` 解析。

## [2026-12-11] Cloud Console UI：决策序号、清空列表、动效

- 决策序列 `<ol>` 不再重复展示 API 内嵌的 `1.` 前缀；移除「演示数据」入口。
- 「清空列表」会话内隐藏任务项；背景渐变、面板阴影、点击波纹与鼠标柔光。

## [2026-12-10] 云端步骤展示具体操作文案

- Cloud Console 时间线、决策序列、规划面板使用 **`operational_step_label`**（如「导航至厨房」「抓取水杯」），不再以「导航至目标 (navigate_to)」代称；结合 intent/goal 与 `step_id`（如 `s_nav_return`）解析地点与物体。

## [2026-12-10] 取物四步规划与决策序列去重

- **P02 Planner**：LLM 仅输出 `navigate_to` 时，对「拿/取/给我」类目标补全 **导航→识别→抓取→导航回用户**（`expanded_fetch_chain`）；不再插入 `observe_scene`；双次 `navigate_to` 禁止具身重排打乱顺序。
- **P03 Task**：`s_nav_return` 等步骤导航至「用户位置」。
- **Prompt**：「导航到厨房拿水杯」四步示例与 target 必填。
- **Cloud Console**：展示 Planner 生效步骤；决策序列按 `step_id` 去重 M0/Task 双写，去掉重复 Done。

## [2026-12-10] 云端意图/规划明细与 place_object 实例化修复

- **Cloud Console**：任务详情展示「意图理解 · 任务规划」（LLM `plan_steps`、parsed JSON、Planner `rationale`/steps）与「Skill → Capability 编排」（拉取 P03 Skill manifest）。
- **E-TASK-0511 / HTTP 400**：`place_object` 实例化补全 `object_ref` / `place_frame` / `location_hint`；Skill 400 响应 `detail` 写入失败事件与 `error_detail`。
- **Replan**：`requestReplan` 不再把失败原因拼进 `goal_text`（避免日志与 rationale 污染）；`replan_reason` 写入 Context intent。

## [2026-12-10] place_object Skill 与放置能力

- 新增 Skill manifest **`place_object`**（编排 `manipulation.plan_place`、轨迹、夹爪）；Capability 种子 **`manipulation.plan_place`**。
- 规则规划路径支持「放到/放置」类目标（observe→nav→recognize→grasp→place）。

## [2026-12-10] LLM plan_steps 422 修复与任务/事件持久化

- **根因**：`intent_parser.system.prompt` 示例将多个 skill 写在单个 `skill_id`（`a|b|c`），LLM 照抄导致 P02 `ValidatePlanSkills` → StartAgent **422**（如 `t-261210-581a35`）；**已调 LLM**（`fallback=false`）。
- **修复**：Prompt 改为多步示例；P05 `expandCompositePlanSteps`、P02 规划前拆分 `|`；Skill manifest 增加 `BenD15-1`。
- **持久化**：Task 落盘 `data/task_service/tasks/{task_id}.json`；M0 追加 `data/event_bus/events.jsonl`；Cloud 列表合并 M0 历史任务（重启后仍可见）。

## [2026-12-10] 具身规划序与任务失败溯源

- **P02 规划**：默认 Skill 序调整为 `observe → navigate → recognize → grasp`；LLM `plan_steps` 按具身优先级重排；意图写入 Context（`PUT /v1/context/{id}/intent`）。
- **P03 Task**：逐步 `step_outcomes`（PENDING/RUNNING/SUCCEEDED/FAILED）；失败写入 `failed_step_id` / `failure`；`task.step.failed` 事件含 `error_code`、`phase`；Orchestrator 绑定 `location`/`target`/`object_ref` 链。
- **Cloud Console**：失败任务展示「失败溯源」面板；时间线 `failed` 状态与步骤错误详情。

## [2026-12-10] 云端任务监控（Cloud Console）

- 新增 **`services/cloud_console`**：FastAPI 聚合 Task / Gateway / M0 Event Bus / Context / Platform；Web UI（任务列表、收到内容、进度、**次序·起止时间·任务名称**、已执行决策序列 / 机器人新决策序列）。
- HTTP：`GET /v1/monitor/tasks`、`GET /v1/monitor/tasks/{id}/dashboard`、`GET /v1/monitor/demo`、`POST /v1/monitor/tasks`（经 P01 代发任务）；演示数据 [`data/cloud_console/demo_dashboard.json`](../data/cloud_console/demo_dashboard.json)。
- 启停：**`./htwos.sh cloud-console`**（`scripts/integration/start_cloud_console.sh`，默认 **:8200**）；[`deployment/ros_v1_ports.json`](../deployment/ros_v1_ports.json) 登记 `cloud-console`。
- Python **3.8** 兼容：FastAPI 路由使用 `Optional[...]`；启动脚本检测并重建残缺 `.venv`。
- 细节见 [`services/cloud_console/CHANGELOG.md`](../services/cloud_console/CHANGELOG.md)、[`services/cloud_console/README.md`](../services/cloud_console/README.md)。

## [2026-12-10] P05 Model Registry / Runtime 分离与统一推理

- `model_runtime_cpp`：**管理面**（Registry/Manager）与 **执行面**（Runtime/Scheduler/Router）分离；`POST /v1/infer` 统一 Agent/Planner/Skill；RKLLM/OE-LLM Native Provider 桩；**Action Output Guard**。见 [`docs/model_runtime/ARCHITECTURE.md`](model_runtime/ARCHITECTURE.md)。

## [2026-12-09] 导航/抓取/识别 Skill 与 Provider 种子（VLA/VLM 预留）

- Skill：**`recognize_target`**；能力种子 **`vision.target_recognition`**、**`cognition.vlm_infer`**；Provider 补全导航/操作/夹爪/VLA/VLM；`invoke/sync` **默认成功** + 可选 `HTWOS_PROVIDER_TRY_MODEL_INFER`。

## [2026-12-09] 时序图 01 任务内容（goal）全链路日志

- 公共 **`clipLogText`**；Task / P02 / P03 / P01 / M0 的 `traceLog` 与 Event payload 含 **`goal` / `task_goal`**；`seq01_trace_logs`、`m0_events_detail`、`smoke_seq01` 断言/摘要任务文本。详见 [`integration/CHANGELOG.md`](integration/CHANGELOG.md) **1.0.8**。

## [2026-12-09] 时序图 02 Skill / Capability / Provider 可观测

- **M0**：`GET /v1/events?trace_id=`、`GET /v1/execution-chain?trace_id=`；公共 [`event_publish.hpp`](../interfaces/cpp/include/htwos/common/event_publish.hpp)。
- **P03**：`skill.accepted|started|progress|completed` 事件；Capability 调用使用 `caller_id=skill.executor` + `skill_instance_id`。
- **P04**：`provider_bridge`（`HTWOS_PROVIDER_URL`）、`GET /v1/invocations?trace_id=`；Invoke 发布 `capability.*` / `provider.*`。
- **Provider**：种子 `camera_provider` / `vision_provider` / `localization_provider@rk3588-01`。
- 验收：`htwos.sh test-seq02` → [`smoke_seq02.sh`](../scripts/integration/smoke_seq02.sh)；缺口表 **D-16**。

## [2026-12-09] 设计对齐：M0 / CM / MM / 意图推理（时序图 01 延伸）

- 独立进程：**event_bus (8098)**、**context (8096)**、**memory (8094)**；`plugins.manifest.json` 启停与 `HTWOS_*_URL`。
- **P02**：远程 Context/Memory；**Model** `intent.understand.v1` → `IntentInferencer` + `data/models/*.weights.json`。
- **M1/P02** 双写 M0 事件；`smoke_seq01` 扩展 M0/CM/MM/P05 检查。

## [2026-12-09] 修复 test-seq02 Skill 进程崩溃

- **根因**：Capability `caller_id` 误用实例 ID → `E-CAP-1004`；Skill 将 `E-CAP-*` 当作 `SkillServiceError` 码 → `unknown error code` → **进程 terminate**。
- **修复**：HTTP Invoke 区分 `skill.executor` 与 `skill_instance_id`；Capability 失败统一映射 **`E-SKILL-0522`**；错误表补 **0520–0522**。

## [2026-12-09] Gateway 时序图 01 验收文档与冒烟加固

- [`docs/integration/SEQ01_GATEWAY_FLOW.md`](integration/SEQ01_GATEWAY_FLOW.md)：设计时序 ↔ Task/Gateway/P02 实现映射与测试方法。
- `smoke_seq01.sh`：日志关键字断言 + Agent `task_graph_id` 校验。

## [2026-12-09] P02 Agent Runtime（时序图 01）

- `intelligence_service_cpp`：Context / Memory / Model / Planner / Skill 校验流水线；HTTP `StartAgent`/`RequestReplan` 等。
- `task_service_cpp`：编排改调 `/v1/agent/start`；失败重试走 `RequestReplan`。
- 数据：`data/intelligence/memory/`；`smoke_seq01.sh` / `htwos.sh test-seq01`。

## [2026-12-09] Linux 一键启停（start_stack）

- `start_stack.sh`：x86_64 默认本机 `build/`（`--native`），不再误用 RCU `build-rk3588`；缺可执行文件或健康检查失败时明确报错；日志 `deployment/runtime/logs/`。
- `manifest_util.py` 增加 `plugin-meta`；`plugins.manifest.json` 补全 Linux 可执行路径；`start_stack.sh` / `stop_stack.sh` 可执行。

## [2026-12-09] Linux 离线依赖（HtwosFetchDeps）

- 新增 [`interfaces/cpp/cmake/HtwosFetchDeps.cmake`](../interfaces/cpp/cmake/HtwosFetchDeps.cmake)：默认 `HTWOS_PREFER_VENDOR_DEPS=ON`，各 C++ 服务共用 `capability_service_cpp/vendor` 的 json/httplib，无需访问 GitHub。
- 未 vendoring googletest 时默认关闭各服务单元测试；可用 `HTWOS_GITHUB_MIRROR` 或 `-D*_BUILD_TESTS=ON` 在可联网环境启用。
- `platform_service_cpp`：补充 `interfaces/cpp/include` 与 Linux `Threads::Threads`。

## [2026-12-09] Linux 编译异常修复（Windows 缓存 / FetchContent）

- `clean_stale_cmake_builds.sh`、`htwos.sh clean-build`：清除 MinGW/Windows 残留 `build/`，修复 CMake `CompilerId` UTF-8 误报。
- `build_linux.sh`：默认 `gcc-10`/`g++-10`；加强缓存检测；`--no-deps` 仅编 Task；FetchContent 详细日志。

## [2026-12-09] Linux 统一编译脚本（本机 + RK3588）

- 新增 [`scripts/integration/build_linux.sh`](../scripts/integration/build_linux.sh)：`--target auto|native|rk3588`；x86_64 默认 `build/`，板端默认 `build-rk3588/`。
- [`htwos.sh`](../htwos.sh)：`build` · `build-native` · `build-rk3588`；[`BUILD_AND_TEST.md`](development/BUILD_AND_TEST.md) §0。
- `manifest_util.py` 增加 `--native` 解析本机产物；Task Linux 链接 `Threads::Threads`。

## [2026-12-08] 可观测性与 Task C++ 联调加固

- **链路日志类别**：行格式增加 `HTTP请求` / `HTTP响应` / `内部`；入站含 client_ip、method、path、query、body 摘要，出站含 status、resp_len；`log_seq` 关联同一事务（[`trace_log.hpp`](../interfaces/cpp/include/htwos/common/trace_log.hpp)、[`http_access_log.hpp`](../interfaces/cpp/include/htwos/common/http_access_log.hpp)）。
- **文件落盘**：`HTWOS_brain/logs/{服务名}/`，`YYYYMMDD-HH-{服务名}.log`，单文件 500MB 轮转、保留 30 天；环境变量见 [`logs/README.md`](../logs/README.md)、[`TRACE_LOG.md`](observability/TRACE_LOG.md)（[`trace_file_sink.hpp`](../interfaces/cpp/include/htwos/common/trace_file_sink.hpp)）；各 C++ 服务 `main` 调用 `initServiceFileLogging`。
- **UTF-8**：[`HtwosUtf8.cmake`](../interfaces/cpp/cmake/HtwosUtf8.cmake)；控制台与文件统一 UTF-8 写入，避免中文乱码。
- **Task `task_service_cpp`**：修复 `GET .../status` 序列化崩溃；`httplib` 查询参数默认值；MinGW `ws2_32` 链接；调度日志字段顺序统一；冒烟脚本 [`services/task_service_cpp/scripts/smoke_api.ps1`](../services/task_service_cpp/scripts/smoke_api.ps1)（18 项，可自动起进程）。
- **Gateway**：挂载 HTTP 访问日志（`P01网关`）。

## [2026-12-08] 设计思路 ↔ 工程对齐（代码落点）

- 缺口表 [`docs/implementation/DESIGN_ALIGNMENT_GAP.md`](implementation/DESIGN_ALIGNMENT_GAP.md)；门禁 [`scripts/architecture/check_design_alignment.py`](scripts/architecture/check_design_alignment.py)。
- M1：`TaskState::INTERRUPTED`、`POST /v1/tasks/{id}/safety_incident`。
- M7：`action_arbitration`、`POST /v1/actions/arbitrate`、单测；`interfaces/proto` 同步 10 份合约 proto。
- `docs/设计思路.md` 图05 情况 C：失败迁态改经 M1 权威 API。

## [2026-12-08] 设计思路时序图勘误

- `docs/设计思路.md`：修正 M1 状态权威、M7→M8 执行链、MCU L3 并行、Action Arbitration；补充 Proto/工程映射表与 V1 缺口说明。

## [2026-12-08] Protobuf 纳入工程与九进程映射

- 权威目录 `interfaces/proto/`（同步脚本 `scripts/architecture/sync_contract_proto.py`）。
- CMake `htwos::contract_proto`、C++20 头 `interfaces/cpp/include/htwos/contract/`。
- `deployment/process_contract_mapping.json`、PLUG-009。

## [2026-12-08] Linux ARM RCU 一键编译

- `htwos.sh`、`build_stack.sh`、`deployment/rcu_profiles.json`、CMake 工具链；详见 `docs/development/BUILD_ARM_RCU.md`。

## [2026-12-08] 一键编译启动（FreeSWITCH 式加载）

- 新增 `htwos.ps1` / `htwos.cmd`、`deployment/htwos.modules.conf`；manifest 增加 `cmake_project`。
- 联调栈 `start_stack.ps1` 支持配置 autoload 与命令行动态 load。

## [2026-12-08] 链路日志

- 新增 [`docs/observability/TRACE_LOG.md`](observability/TRACE_LOG.md) 与 `htwos/common/trace_log.hpp`。
- 主链路透传：Gateway、Task、Intelligence、Skill、Control。

## [2026-12-07] HTTP 接口整合文档

- 新增 [`docs/HTWOS_HTTP_API_REFERENCE.md`](HTWOS_HTTP_API_REFERENCE.md)：全栈 REST 单文档索引；各服务 `API.md` **原文保留**。

## [2026-12-07] 治理准入与主链延伸

- 新增 [`AGENTS.md`](../AGENTS.md)、[`docs/architecture/system-baseline-v1.0.md`](architecture/system-baseline-v1.0.md)、[`module-ownership.md`](architecture/module-ownership.md)、[`docs/implementation/`](implementation/)。
- 新增 `.cursor/rules/` 基线规则与 `scripts/architecture/check_dependency_whitelist.py`。
- Task 编排闭环 IT-11/12；Skill→Capability IT-13；Gateway IT-14；Control/Safety M4 IT-15/16。

## [2026-12-07] Robot OS V1.0 联调与可拔插

- 新增 [`docs/development/BUILD_AND_TEST.md`](development/BUILD_AND_TEST.md)（编译与测试详细指南），根 README 已链接。
- 新增九进程插件清单、联调启停脚本、IT-01～IT-13 集成测试。
- 补齐 Gateway / Platform / Control / Model / Data / Intelligence / Communication 文档与验收范围。
- 规约索引：[`docs/standards/V1_IMPLEMENTATION_INDEX.md`](standards/V1_IMPLEMENTATION_INDEX.md)。