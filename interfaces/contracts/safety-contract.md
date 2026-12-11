# Safety Contract（§15.7 索引）

| 状态 | 说明 |
| --- | --- |
| `normal` | 常规限幅 |
| `limited` | 更严格速度上限 |
| `emergency_stop` | 拒绝一切 Action Chunk（`E-SAF-0001`） |

**HTTP：** `GET /v1/safety/state`，`POST /v1/safety/emergency_stop|limited|recover`  
**测试：** IT-16、CTL-UT-02