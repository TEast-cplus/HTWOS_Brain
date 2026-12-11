# robot-gateway 测试范围

| 服务版本 | 1.0.0-cpp |
| --- | --- |
| 单元测试 | `services/gateway_service_cpp` → `gateway_service_tests` |
| 集成 | IT-04、IT-05、**IT-14**（Gateway 全链 E2E） |

| 用例 | 类型 | 预期 |
| --- | --- | --- |
| GW-UT-01 | `GatewayHealth.contractFieldsPresent` | `contract=gateway@1.0.0`, `process_id=P01` |
| GW-IT-04 | 全栈 | `/v1/health` 200 |
| GW-IT-05 | 全栈 | `POST /v1/tasks` 经网关创建任务 |
| GW-IT-14 | 全栈 | 经 P01 提交无 steps 任务，轮询 `SUCCEEDED`（同 IT-14） |

验收：单元 + 集成必选用例通过率 **100%**。