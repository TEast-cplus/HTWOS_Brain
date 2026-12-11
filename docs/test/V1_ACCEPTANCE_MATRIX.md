# Robot OS V1.0 验收矩阵（HTW-ROS-STD-001 §16）

**规范：** [`Robot OS V1.0 建设规范与验收标准.md`](../Robot%20OS%20V1.0%20建设规范与验收标准.md)  
**更新：** 2026-12-07  

| # | 验收类别 | 级别 | 工程落点 | 自动化测试 | 状态 |
| --- | --- | --- | --- | --- | --- |
| 01 | Process Management | P0 | `processes/` + `platform_service_cpp` + `scripts/integration/*` | `platform_service_tests` + IT-01～03 | MVP |
| 02 | Interface Contract | P0 | `interfaces/` | 各服务 GTest/doctest | 进行中 |
| 03 | Task | P0 | `task_service_cpp` | `task_service_tests` | 已实现 |
| 04 | Skill | P0 | `skill_service/cxx` | cxx tests | 已实现 |
| 05 | Capability | P0 | `capability_service_cpp` | 12 用例 | 已实现 |
| 06 | HAL / Provider | P0 | `provider_service/cxx` + `hal/` | provider tests | 已实现 |
| 07 | Model | P0 | `model_runtime_cpp` | `model_runtime_tests` | MVP |
| 08 | Navigation | P1 | capability `navigation.*` + 后续 Nav 栈 | 契约种子 | 预留 |
| 09 | Perception | P1 | capability `camera.*` / model YOLO | 待数据集 | 预留 |
| 10 | Safety | P0 | `control_service_cpp` | `control_service_tests` | MVP |
| 11 | Fault Recovery | P0 | `platform_service_cpp` 探测 + 进程 Manifest | 人工/注入 | MVP |
| 12 | Data | P1 | `data_service_cpp` | 待补 | 轻量 MVP |
| 13 | Performance | P0 | `GET /v1/metrics/system` 占位 | 板端实测 | 待实测 |
| 14 | Simulation | P2 | `provider_service` Sim Provider | HAL 测试 | 部分 |

## 验收报告字段（§16.2）

每项正式验收须填写：测试编号、版本、环境、设备、输入、步骤、预期/实际、日志、性能数据、结论、负责人与日期。

## 相关测试范围文档

| 服务 | 文档 |
| --- | --- |
| Capability | [`docs/capability_service/TEST_SCOPE.md`](../capability_service/TEST_SCOPE.md) |
| Task | [`docs/task_service/TEST_SCOPE_AND_ACCEPTANCE.md`](../task_service/TEST_SCOPE_AND_ACCEPTANCE.md) |
| Provider | `services/provider_service/docs/TEST_SCOPE.md` |
| Platform / Gateway / Control / Model | 各服务 `docs/*` |
| **全栈联调** | [`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md)（IT-01～10） |