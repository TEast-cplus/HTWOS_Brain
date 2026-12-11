# Cloud Console 变更日志

## [0.1.0] - 2026-12-10

### 新增

- 云端管理平台服务：聚合 `GET /v1/tasks`、任务详情 / 事件、M0 `execution-chain`、Context、Platform 健康。
- 仪表盘 API：`GET /v1/monitor/tasks/{task_id}/dashboard`（进度、时间线、`plan_steps` 标签、决策序列归一化）。
- 静态 Web UI：`static/index.html`（默认加载演示数据、5s 自动刷新）。
- `POST /v1/monitor/tasks`：经 Gateway 下发任务（可选 `X-Trace-Id`）。
- 演示包：`data/cloud_console/demo_dashboard.json`。
- 仓库集成：`./htwos.sh cloud-console`、端口 `8200`（`deployment/ros_v1_ports.json`）。

### 修复

- Ubuntu **Python 3.8**：路由注解避免 `str | None`，改用 `typing.Optional`。
- 启动脚本：删除无 `pip`/`uvicorn` 的半残 `.venv` 并自动装依赖；启动前 `import app.main` 预检。