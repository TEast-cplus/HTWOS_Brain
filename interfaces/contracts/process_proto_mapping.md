# 九进程 · 逻辑模块 · Protobuf 映射

机器可读配置：[`deployment/process_contract_mapping.json`](../../deployment/process_contract_mapping.json)

## 原则

1. **单一消息源：** 领域对象以 `interfaces/proto/htwos/**/v1/*.proto` 为准；C++ 通过 `#include "htwos/contract/v1/<domain>.hpp"` 使用生成类型。
2. **禁止第二套 struct：** 各 `services/*` 不得再定义与 Proto message 同名的并行结构（遗留 `types.hpp` 处于迁移期，新代码禁止扩展）。
3. **HTTP：** 当前 REST 为 Proto 的 JSON 投影；新接口须可追溯到对应 `message` / `rpc`。
4. **gRPC：** 进程间强类型边界以 `.proto` 中 `service` 为清单（见 `interfaces/proto/CONTRACT_CATALOG.md`）。

## 进程 ↔ gRPC Service（宿主）

| 进程 | 名称 | 托管模块 | gRPC Service |
| --- | --- | --- | --- |
| — | `task_service_cpp` | M1 | `htwos.task.v1.TaskService` |
| P02 | robot-intelligence | M2 | `htwos.agent.v1.AgentService` |
| P03 | robot-skill-runtime | M4 | `htwos.skill.v1.SkillService` |
| P04 | robot-capability | M5 | `htwos.capability.v1.CapabilityService` |
| P05 | model-runtime | M6 | `htwos.model.v1.ModelService` |
| P06 | robot-communication | — | 适配 `htwos.events.v1.EventBusService`（目标） |
| P08 | robot-control | M7 | `htwos.action.v1.ActionService` |
| P01 | robot-gateway | — | 北向 HTTP，客户端调用 M1 |
| P07 | robot-data | — | 使用 `common.v1.DataReference` 等 |
| P09 | robot-platform | — | 无领域 gRPC 宿主 |

**M3 Embodied**、**M8 Device** 由 P08 / `provider_service` 与适配层承载（见 JSON `adjunct_services`）。

## 构建

```bash
# 同步 .proto（若 interfaces/proto 不足 10 个文件，CMake 配置阶段也会自动执行）
python scripts/architecture/sync_contract_proto.py

cmake -S interfaces -B build/interfaces -DHTWOS_CONTRACT_GRPC=OFF
cmake --build build/interfaces
```

生成库：`htwos::contract_proto`（及可选 `htwos::contract_grpc`）。