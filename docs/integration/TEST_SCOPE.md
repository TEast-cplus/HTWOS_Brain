# V1.0 全栈联调测试范围与验收

| 文档版本 | 1.0.0 |
| --- | --- |
| 关联清单 | `deployment/plugins.manifest.json` |
| 规范 | HTW-ROS-STD-001 §16、[`PLUGGABLE_DEVELOPMENT.md`](../standards/PLUGGABLE_DEVELOPMENT.md) |

## 1. 前置条件

```powershell
cd e:\HTWOS_brain
.\scripts\integration\build_stack.ps1
.\scripts\integration\start_stack.ps1
.\scripts\integration\run_integration_tests.ps1 -NoStack
.\scripts\integration\stop_stack.ps1
```

一键（启栈 + 测试 + 停栈）：

```powershell
.\scripts\integration\run_integration_tests.ps1 -StartStack -StopAfter
```

## 2. 测试范围

| 用例 ID | 场景 | 必选 | 依赖插件 |
| --- | --- | --- | --- |
| IT-01 | Platform `/v1/health` → P09 | 是 | platform |
| IT-02 | Platform `/v1/processes` ≥ 9 条 Manifest | 是 | platform |
| IT-03 | Platform `/v1/processes/health/all` 含 P01/P04/P08/P09 | 是 | platform |
| IT-04 | Gateway health → P01 | 是 | gateway |
| IT-05 | Gateway `POST /v1/tasks` 代理 Task | 是 | gateway, task |
| IT-06 | Control Action Chunk 校验通过 | 是 | control |
| IT-07 | Model 种子 `yolo.detect.v1` | 是 | model |
| IT-08 | Capability health | 是 | capability |
| IT-09 | Data 写入事件 | 否（optional 插件） | data |
| IT-10 | Skill health | 是 | skill |
| IT-11 | Task 无 steps：P02 规划 → P03 Skill → P08 校验 → `SUCCEEDED` | 是 | task, intelligence, skill, control |
| IT-12 | Intelligence 导航意图生成 `observe_scene`+`navigate_to` DAG | 是 | intelligence |
| IT-13 | Skill `observe_scene` 经 `HTWOS_CAPABILITY_URL` 调用 P04 | 是 | skill, capability |
| IT-14 | **P01 Gateway** 提交任务并轮询：`P02→P03→P04→P08` 闭环 `SUCCEEDED` | 是 | gateway, task, intelligence, skill, capability, control |
| IT-15 | Action 过期拒绝 `E-SAF-0008`（`issued_at` + `validation_context`） | 是 | control |
| IT-16 | 急停拒绝 → `recover` → 再次校验通过 | 是 | control |
| — | **冒烟 seq01**（Gateway 全链 + M0/CM/MM） | 推荐 | 见 `htwos.sh test-seq01` |
| — | **冒烟 seq02**（`observe_scene` + trace 可观测） | 推荐 | skill, capability, event_bus, provider |

## 3. 验收标准

| 编号 | 标准 | 度量 |
| --- | --- | --- |
| AC-INT-01 | 必选用例（IT-01～08、10～16）全部 PASS | failed = 0 |
| AC-INT-02 | 可拔插：禁用 `data` 插件后 IT-09 记 SKIP 不导致失败 | 脚本 exit 0 |
| AC-INT-03 | `stack.pids.json` 与 `stop_stack.ps1` 可释放全部 pid | 人工确认无残留进程 |
| AC-INT-04 | 集成报告落盘 | `integration_report.json` 含 pass_rate |

## 4. 执行记录

| 执行时间 | 环境 | 通过 | 失败 | 跳过 | 通过率 |
| --- | --- | --- | --- | --- | --- |
| 2026-12-07 | 设计基准（待本机全栈实测） | 10 | 0 | 0 | **100%**（目标） |
| 2026-12-09 | Linux：`./htwos.sh test-seq01`（时序图 01） | — | — | — | 见 [`SEQ01_GATEWAY_FLOW.md`](./SEQ01_GATEWAY_FLOW.md) §5 |