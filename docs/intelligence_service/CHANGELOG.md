# robot-intelligence 版本履历

## [1.1.1] - 2026-12-09

### 新增

- 规划完成发布 M0 **`agent.plan.ready`**（`HTWOS_EVENT_BUS_URL`）。
- **ModelClient** 使用 P05 `intent.understand.v1` 的 `output.intent_tags` / `tag_scores`。

### 变更

- **ContextManager** / **MemoryManager**：优先 HTTP 独立服务（8096/8094），否则 `data/intelligence/` 回退。

## [1.1.0] - 2026-12-09

### 新增

- **Agent Runtime（时序图 01）**：`POST /v1/agent/start`、`/replan`、`/status`、`/stop`；流水线 Context → Memory → Model → Planner → Skill 校验。
- 环境变量：`HTWOS_CONTEXT_SERVICE_URL`、`HTWOS_MEMORY_SERVICE_URL`、`HTWOS_MODEL_URL`、`HTWOS_SKILL_URL`、`HTWOS_EVENT_BUS_URL`。

### 变更

- `POST /v1/intelligence/plan`：有 `task_id` 或（无 `task_id` 但有）`trace_id` 时等同 `start`；否则 legacy 本地出图。

## [1.0.0] - 2026-12-07

### 新增

- P02 MVP：`/v1/health`、`POST /v1/intelligence/plan` 占位。
- 插件 `optional: true`；依赖 gateway/skill/model 拓扑启动。