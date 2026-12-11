# robot-gateway（P01）接口文档

**依据：** HTW-ROS-STD-001 §2.2 P01、§4 Task 对外入口  
**实现：** `services/gateway_service_cpp`  
**默认端口：** `8080`

## 健康检查

`GET /v1/health` — 返回 `process_id=P01`、`contract=gateway@1.0.0`。

## Task 代理

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| POST | `/v1/tasks` | 转发至 `TASK_SERVICE_BASE_URL`（默认 `http://127.0.0.1:8089`） |
| GET | `/v1/tasks/{task_id}` | 同上 |

透传 `X-Trace-Id`、`X-Request-Id`；Body 内 `trace_id` 可补全头字段（§3.3）。

## 错误码

| 代码 | 含义 |
| --- | --- |
| E-GW-1001 | Task 服务不可达 |