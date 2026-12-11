# robot-control（P08）接口文档

**依据：** HTW-ROS-STD-001 §11、§15.6 Action、§15.7 Safety  
**实现：** `services/control_service_cpp`  
**默认端口：** `8095`

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P08`，`contract=safety@1.0.0` |
| GET | `/v1/safety/state` | 当前安全状态 |
| POST | `/v1/safety/emergency_stop` | 软件急停（SAFE-001 联调占位） |
| POST | `/v1/safety/limited` | 进入限速模式（`limited`） |
| POST | `/v1/safety/recover` | 恢复安全态，body 可选 `{"safety_state":"normal"}` |
| POST | `/v1/actions/chunks/adapt` | Action Adapter：提案 → 规范 Chunk（补 `issued_at`/frame） |
| POST | `/v1/actions/chunks/validate` | Safety 校验；body 可为 `chunk` + 可选 `validation_context.now_monotonic_ns` |

**错误码（节选）：** `E-SAF-0001` 急停；`E-SAF-0003` 超速；`E-SAF-0006` 缺 frame；`E-SAF-0007` 非法 frame；`E-SAF-0008` 过期/陈旧；`E-SAF-0009` 缺有效期。

**重启策略：** 见 `processes/P08_robot_control.json` — 不得无条件自动重启。