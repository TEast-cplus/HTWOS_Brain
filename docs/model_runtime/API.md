# model-runtime（P05）接口文档

**依据：** HTW-ROS-STD-001 §8、§15.5 Model Contract  
**实现：** `services/model_runtime_cpp`  
**默认端口：** `8092`

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | 服务健康（含 `planes`） |
| GET | `/v1/runtime/health` | **执行面**健康、已加载实例数 |
| GET | `/v1/runtime/instances` | 已加载模型实例（不依赖 Registry 可达） |
| GET | `/v1/models` | **管理面**列表（含 `load_state`） |
| POST | `/v1/models/register` | 注册 Manifest（统一契约，禁止厂商 SDK 字段） |
| POST | `/v1/models/{id}/load` | 管理面触发 → 执行面加载 |
| POST | `/v1/models/{id}/unload` | 卸载执行面实例 |
| POST | `/v1/infer` | **统一推理**（`caller`: agent / task_planner / skill，`priority`，`input`） |
| POST | `/v1/models/{id}/infer` | 兼容入口；body 可含 `task` / `prompt` |

详见 [`ARCHITECTURE.md`](ARCHITECTURE.md)。