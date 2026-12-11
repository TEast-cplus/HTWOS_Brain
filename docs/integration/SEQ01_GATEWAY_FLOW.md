# 时序图 01：Gateway 创建任务 → System 2 全局规划

对齐 [`docs/设计思路.md`](../设计思路.md) **「任务接入与 System 2 全局规划」**（约 L1118）。本文说明 **V1 HTTP MVP 已实现范围**、**与设计图的差异**、**验收测试方法**。

| 文档版本 | 1.0.0 |
| --- | --- |
| 关联脚本 | [`scripts/integration/smoke_seq01.sh`](../../scripts/integration/smoke_seq01.sh) |
| 一键入口 | `./htwos.sh test-seq01`（需先 `./htwos.sh start`） |

---

## 1. 推荐入口（与设计一致）

**外部请求必须经 P01 Gateway**，不要直接调 P02 的 `/v1/intelligence/plan` 做端到端验收（该路径含 legacy 快捷分支，不含 Task 生命周期）。

```http
POST http://127.0.0.1:8080/v1/tasks
Content-Type: application/json
X-Trace-Id: <your-trace-id>
```

请求体见 `smoke_seq01.sh` 中的 `BODY`（`robot_id`、`input`、`constraints`、`source` 等）。

---

## 2. 时序步骤 ↔ 实现对照

| # | 设计图参与者 / 步骤 | V1 实现 | 代码 / 配置 |
| --- | --- | --- | --- |
| 1 | User → GW：CreateTask | **已实现** | `gateway_service_cpp`：`POST /v1/tasks` 代理 Task（`http_server.cpp`） |
| 2 | GW 鉴权 / 校验 | **部分** | 传递 `X-Trace-Id`；`source.auth_scope` 入 Task 记录，无独立 IAM |
| 3 | GW → TS：CreateTask | **已实现** | `TASK_SERVICE_BASE_URL` → `task_service_cpp` `POST /v1/tasks` |
| 4 | TS 创建 Task ID、ACCEPTED、持久化 | **已实现** | `TaskScheduler::submit`（`scheduler.cpp`） |
| 5 | TS → EB：TaskCreated | **已实现** | `emitState(..., "task.created")` → `HTWOS_EVENT_BUS_URL`（`events.cpp`） |
| 6 | TS → TO：ScheduleExecution | **合并实现** | 无独立 M1 进程；`submit` 内同步 `tryAutoPlan` → `advanceExecution` |
| 7 | TO → AG：StartAgent | **已实现** | `HttpTaskOrchestrator::fetchPlan` → `POST /v1/agent/start`（`orchestrator.cpp`） |
| 8 | AG → CM：InitializeContext | **已实现** | `AgentRuntime::startAgent` + `HTWOS_CONTEXT_SERVICE_URL`（`context_manager.cpp`） |
| 9 | CM → MM：RetrieveRelevantMemory | **已实现** | P02 `MemoryManager` + CM/MM HTTP；manifest 注入 URL |
| 10 | AG → MR：IntentUnderstanding | **已实现** | `ModelClient` → P05 `intent.understand.v1` |
| 11 | AG → PL：GeneratePlan | **已实现** | `generateTaskGraph`（`plan_builder.cpp`） |
| 12 | AG → SR：ValidatePlanSkills | **已实现** | `SkillValidator` → `HTWOS_SKILL_URL` |
| 13 | AG → TO：SubmitTaskGraph | **等价合并** | 规划结果以 `steps[]` 写回 Task Store，无单独 Submit RPC |
| 14 | TO → TS：RUNNING + plan_ref | **等价合并** | `READY` → `RUNNING`（`advanceExecution`）；仅 TS 写 `state` |
| 15 | TS → EB：TaskStateChanged(RUNNING) | **已实现** | `task.started` 事件 |
| 16 | AG → CM：SavePlan | **已实现** | `ContextManager::savePlan` |
| 17 | 执行 Skill 链（时序 02） | **已实现** | `executeSteps` → P03 Skill + P08 校验 → `SUCCEEDED` |

### 已知缺口（设计文档 V1 工程说明一致）

- 独立 **Task Orchestrator (M1)** 进程与 `htwos.agent.v1` gRPC 尚未落地；编排逻辑在 **Task 进程内** `HttpTaskOrchestrator`。
- **Agent 不直接写 Task.state**；迁态均由 Task Service 完成（符合边界六）。
- Gateway **强鉴权**、Protobuf 主 RPC 为后续里程碑。

---

## 3. 测试方法

### 3.1 前置条件

```bash
cd /path/to/HTWOS_brain
./htwos.sh build-native          # 首次或代码变更后
./htwos.sh start                 # 全栈；日志 deployment/runtime/logs/*.log
```

确认 manifest 中 Task 插件：`HTWOS_TASK_EXECUTOR=http`，且 P02 依赖 context / memory / model / event_bus 已拉起（见 [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)）。

### 3.2 自动化验收（推荐）

```bash
./htwos.sh test-seq01
# 等价于：
# bash scripts/integration/smoke_seq01.sh
```

**通过标准：**

- 脚本退出码 `0`，输出 `PASS seq01 trace=... task_id=...`
- 任务终态 **`SUCCEEDED`**，规划步骤 **≥ 2**
- M0 上存在 `task_id` 相关事件
- CM 可查到 `GET /v1/context/{task_id}`
- P02 `GET /v1/agent/agent-{task_id}/status` 返回 `task_graph_id`

脚本末尾会校验 **gateway / task / intelligence** 日志中出现 `trace_id`、`StartAgent`、`SubmitTaskGraph` 等关键字。

### 3.3 手工抽查（可选）

```bash
TRACE="manual-$(date +%s)"
curl -sS -X POST http://127.0.0.1:8080/v1/tasks \
  -H 'Content-Type: application/json' \
  -H "X-Trace-Id: $TRACE" \
  -d @- <<'EOF' | jq .
{
  "robot_id": "robot-001",
  "input": { "type": "text", "content": "导航到桌子边并抓取杯子" },
  "constraints": { "deadline_ms": 120000, "max_retry": 1, "safety_profile": "normal" }
}
EOF

# 任务详情 + 时序关键日志（推荐）
./htwos.sh task-show "<task_id>"

# 仅按 trace / task 打印各服务关键行
./htwos.sh seq01-logs --trace "$TRACE" --task "<task_id>"

# 轮询（含 steps 用 contract，不用 /status）
curl -sS "http://127.0.0.1:8080/v1/tasks/<task_id>" | jq .
curl -sS "http://127.0.0.1:8080/v1/tasks/<task_id>/status" | jq .

# 手工 grep（可选）
grep -F "$TRACE" deployment/runtime/logs/gateway.log deployment/runtime/logs/task.log
grep -E 'StartAgent|SubmitTaskGraph|ValidatePlanSkills' deployment/runtime/logs/intelligence.log | tail
```

### 3.4 停止栈

```bash
./htwos.sh stop
```

---

## 4. 预期日志片段（便于对照时序）

| 服务 | 文件 | 典型关键字 |
| --- | --- | --- |
| P01 | `gateway.log` | `转发创建任务`、`创建任务代理完成`、`goal=`、`trace_id=<TRACE>` |
| Task | `task.log` | `任务接入`、`HTTP 已受理创建任务`、`goal=`、`StartAgent 完成`、`自动规划完成`、`任务进入运行`、`任务执行成功` |
| P02 | `intelligence.log` | `StartAgent`、`goal=` / `semantic_goal`、`GeneratePlan 完成`、`rationale`、`TaskGraph 步骤`、`SubmitTaskGraph`、`推送 EventBus` |
| P03 | `skill.log` | `创建技能实例`、`task_goal=`、`Capability 调用成功`（含 `skill_name` / `capability_id` / `provider_id`） |
| P04 | `capability.log` | `InvokeCapability`（含 `provider_id` / `skill`） |
| Task | `task.log` | `TaskGraph 步骤入图`、`task.step.*` EventBus、`推送 EventBus` |
| M0 | `event_bus.log` | `收到并汇总事件`（含 `goal=`）；API：`./htwos.sh m0-events --trace <TRACE>` |

---

## 5. 执行记录

| 时间 | 环境 | 命令 | 结果 |
| --- | --- | --- | --- |
| 2026-12-09 | Agent 环境全栈 | `./htwos.sh test-seq01` | 需在本机 VirtualBox 复验（Agent 沙箱下网关 POST 不稳定） |
| （你的机器） | Linux x86_64 全栈 | `./htwos.sh test-seq01` | 填写 PASS / FAIL |