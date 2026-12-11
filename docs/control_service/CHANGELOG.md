# robot-control 版本履历

## [1.1.0] - 2026-12-07

### 新增（M4 Action Pipeline）

- `action_pipeline`：Adapter（`/v1/actions/chunks/adapt`）、`issued_at` 时效校验、frame 白名单、`limited` 限速。
- Safety：`POST /v1/safety/limited`、`POST /v1/safety/recover`。
- 校验 body 支持 `chunk` + `validation_context.now_monotonic_ns`（联调可重复）。
- 联调 **IT-15、IT-16**；单元测试扩充。

## [1.0.0] - 2026-12-07

### 新增

- P08 `control_service_cpp`：Safety 状态、软件急停、Action Chunk 校验（§11 / §15.6 MVP）。
- 单元测试 `control_service_tests`：超速拒绝、急停拒绝。
- 集成 **IT-06**；Process Manifest 声明**非无条件自动重启**。