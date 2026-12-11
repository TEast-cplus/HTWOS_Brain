# 《设计思路》↔ HTWOS_brain 对齐缺口表

依据：[`docs/设计思路.md`](../设计思路.md)（七条边界、时序图 01–08）、[`system-baseline-v1.0.md`](../architecture/system-baseline-v1.0.md)、[`deployment/process_contract_mapping.json`](../../deployment/process_contract_mapping.json)。

**图例：** ✅ 已对齐 · 🟡 部分/MVP · ❌ 未实现 · 📋 仅文档/门禁

| ID | 设计思路要点 | 工程现状 | 状态 | 下一步 |
| --- | --- | --- | --- | --- |
| D-01 | 边界六：仅 M1 写 Task 状态 | `task_service_cpp` 状态机；P02 无写状态 API | ✅ | 保持；禁止 Intelligence 增迁态 API |
| D-02 | 边界七：M7→M8 `ApplyActuatorOutput` | Control 仅有 chunk adapt/validate；无 M8 gRPC/Provider 下发电调 | 🟡 | 接入 `provider_service` HAL 或 Device 适配层 |
| D-03 | Action Arbitration 多源抢占 | `action_arbitration` + `POST /v1/actions/arbitrate` + 单测 | 🟡 | 与会话 ID、valid_until 对齐 proto |
| D-04 | `execution_permit_token` | Safety 校验通过未签发 token 字段 | 🟡 | 扩展 `validateActionChunk` 返回值 |
| D-05 | L3 `INTERRUPTED` 迁态 | `INTERRUPTED` + `POST /v1/tasks/{id}/safety_incident` + scheduler 单测 | 🟡 | Control 急停联动 Task（可选 env） |
| D-06 | M2 AgentService / Context / Memory | P02 `AgentRuntime` + 独立 `context_service_cpp`(8096) / `memory_service_cpp`(8094)；`HTWOS_*_SERVICE_URL` 远程优先 | 🟡 | gRPC AgentService；CM/MM 与 P02 内嵌双模式收敛 |
| D-07 | M3 EmbodiedExecutionService | 逻辑落在 Provider/Skill；无独立 embodied 进程 | 🟡 | 长期：Provider 行为会话或独立服务 |
| D-08 | M0 Event Bus 与 M1 解耦 | 独立 `event_bus_service_cpp`(8098)；Task/P02 `HTWOS_EVENT_BUS_URL` 双写本地+M0 | 🟡 | gRPC Publish/Subscribe；流式 Watch |
| D-09 | Registry 本地 Cache（边界四） | Skill/Capability 内存注册；无统一 Cache 层 | 🟡 | 启动预加载（时序图 06）固化 |
| D-16 | 时序图 02 Skill→Cap→Provider 可观测 | P03 事件+M0 `execution-chain`；P04 `invocations?trace_id`+Provider 桥；`test-seq02` | 🟡 | 流式 Progress；Skill Scheduler 资源租约 |
| D-10 | Protobuf 单一消息源（PLUG-009） | `interfaces/proto` + `htwos::contract_proto` | 🟡 | 业务 JSON 逐步迁 proto/json_util |
| D-11 | 模型控制面/推理面分离（图 04） | `intent.understand.v1` 走 `IntentInferencer`+权重 JSON（`engine=intent_v1`）；P02 `ModelClient` 消费 `output.intent_tags` | 🟡 | ONNX/GPU 与 Router/Scheduler 拆分 |
| D-12 | 虚实 Provider 选择（图 07） | `provider_service` 种子 sim/remote | 🟡 | Capability 绑定 execution_mode |
| D-13 | 云边不直驱电机（图 08） | Gateway 仅代理 HTTP | ✅ | 文档约束即可 |
| D-14 | 启动拓扑（图 06） | P09 `plugins.manifest` + `start_stack` | ✅ | 补 M7 在启序中的显式 health |
| D-15 | 分级恢复 L0–L3（图 05） | IT-15/16 急停；Task 无完整 L2 replan 钩子 | 🟡 | `RequestReplan` 与 M1 编排闭环 |

## 自动化核对

```bash
python scripts/architecture/sync_contract_proto.py   # D-10 前置
python scripts/architecture/check_design_alignment.py
python scripts/architecture/check_dependency_whitelist.py
```

## 与验收映射

| 缺口 ID | 相关 IT / 文档 |
| --- | --- |
| D-03/D-04/D-05 | IT-15、IT-16；`docs/control_service/TEST_SCOPE.md` |
| D-06/D-15 | IT-11/12；`docs/intelligence_service/TEST_SCOPE.md` |
| D-10 | PLUG-009；`interfaces/contracts/process_proto_mapping.md` |
| D-14 | `docs/integration/TEST_SCOPE.md` IT-01 |

变更时请同步更新本表状态列，并在 [`development-log.md`](development-log.md) 记一条。