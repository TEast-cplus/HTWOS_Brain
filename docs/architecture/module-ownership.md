# 模块职责矩阵（V1.0）

| 逻辑模块 | 进程/服务 | 唯一职责 | 可调用（下游） | 禁止 |
| --- | --- | --- | --- | --- |
| API Gateway | P01 `gateway_service_cpp` | 外部接入、认证、Task API 代理 | Task Service | 模型推理、任务状态写入 |
| Task Service | `task_service_cpp` | Task 生命周期与调度 | Intelligence、Skill（编排器） | 业务算法、直控硬件 |
| Intelligence | P02 `intelligence_service_cpp` | 意图→Task Graph | Model（未来）、只读上下文 | 写 Task 状态、直调 Skill |
| Skill Runtime | P03 `skill_service/cxx` | Skill 注册与实例 | Capability、Model、Control | CAN/电机、Task 状态 |
| Capability | P04 `capability_service_cpp` | 能力契约与路由 | Provider | Task/Skill 状态机 |
| Model Runtime | P05 `model_runtime_cpp` | 模型注册与推理 | Backend/Worker | Task 调度 |
| Communication | P06 | 总线/ROS Adapter（可选） | HAL | 业务决策 |
| Data | P07 | 数据记录（可选） | — | 执行授权 |
| Control | P08 `control_service_cpp` | Action 校验、Safety MVP | 控制器 API（未来） | LLM 安全判断 |
| Platform | P09 `platform_service_cpp` | 进程清单与健康 | 各进程 health | 业务执行 |
| Provider | `provider_service/cxx` | 能力实现与租约 | HAL | 任务编排 |

**原则：一项职责一个权威所有者。**

与《设计思路》逐条对照及未完成项见 [`docs/implementation/DESIGN_ALIGNMENT_GAP.md`](../implementation/DESIGN_ALIGNMENT_GAP.md)。