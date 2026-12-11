# P02 Intelligence / Agent Runtime HTTP API

对齐《设计思路》**时序图 01**：Task Service 编排器调用 `StartAgent`，Agent Runtime 完成 Context → Memory → Model → Planner → Skill 校验，返回 **Task Graph**（JSON）。**不**提供 Task 迁态 API（边界六）。

契约参考：`htwos.agent.v1.AgentService`（HTTP 映射，非 gRPC）。

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | 健康检查 |
| POST | `/v1/agent/start` | **StartAgent**：入参含 `task_id`、`robot_id`、`input` |
| GET | `/v1/agent/{agent_id}/status` | **GetAgentStatus** |
| POST | `/v1/agent/{agent_id}/replan` | **RequestReplan** |
| POST | `/v1/agent/{agent_id}/stop` | **StopAgent** |
| POST | `/v1/intelligence/plan` | 兼容旧客户端；带 `task_id`（或无 `task_id` 但有 `trace_id`）时等同 `start` |

环境变量：`HTWOS_BRAIN_ROOT`（上下文/记忆目录）、`HTWOS_MODEL_URL`、`HTWOS_SKILL_URL`。

数据目录：`data/intelligence/context/`、`data/intelligence/memory/`。

集成测试：`scripts/integration/smoke_seq01.sh`（需全栈已启动）。