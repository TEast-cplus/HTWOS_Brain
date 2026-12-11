# HTWOS Cloud Console（云端管理平台）

聚合 **Gateway / Task / M0 Event Bus / Context / Platform** 的只读监控 API，并提供 Web 控制台查看任务进度、时间线步骤与决策序列。

## 依赖

```bash
cd services/cloud_console
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

## 启动

需先启动 HTWOS 栈（`./htwos.sh start`），含 Task `8089`、Gateway `8080`、M0 `8098`、Context `8096` 等。

```bash
export HTWOS_BRAIN_ROOT=/path/to/HTWOS_brain
cd services/cloud_console
source .venv/bin/activate
uvicorn app.main:app --host 0.0.0.0 --port 8200
```

浏览器打开：**http://127.0.0.1:8200/**

- 左侧：任务列表（来自 `GET /v1/tasks`）
- 右侧：任务仪表盘（`/v1/monitor/tasks/{task_id}/dashboard`）
## 自测

```bash
export HTWOS_BRAIN_ROOT=/path/to/HTWOS_brain
python3 services/cloud_console/tests/run_selfcheck.py
# 或（含 HTTP 冒烟 + 可选 E2E）
./scripts/integration/test_cloud_console_selfcheck.sh
```

## HTTP API

| 方法 | 路径 | 说明 |
|------|------|------|
| GET | `/v1/health` | 本服务健康 |
| GET | `/v1/monitor/upstream` | 探测各上游 `/v1/health` |
| GET | `/v1/monitor/tasks` | 任务列表（代理 Task） |
| GET | `/v1/monitor/tasks/{id}/dashboard` | 聚合仪表盘 JSON |

环境变量与 `deployment/ros_v1_ports.json` 对齐：`HTWOS_GATEWAY_URL`、`HTWOS_TASK_URL`、`HTWOS_EVENT_BUS_URL`、`HTWOS_CONTEXT_SERVICE_URL` 等。

## 数据映射说明

- **收到内容**：任务 `goal` / `input.content`
- **次序 / 起止时间 / 任务名称**：优先 Context 中 LLM `plan_steps` 的 `label`/`description`；否则 Task Graph / `task.step.*` 事件时间戳推算
- **已执行决策**：M0 上 `task.step.*`、`capability.invoke.*` 等事件归一化为 `Place` / `Scan` / `Navigate_to` 等行
- **新决策序列**：尚未完成的 Task Graph 步骤 + `Done()`

规划阶段若需在时间线显示中文子任务名，建议在模型 `plan_steps` 中增加 `label` 字段，并由 Intelligence 写入 Context。