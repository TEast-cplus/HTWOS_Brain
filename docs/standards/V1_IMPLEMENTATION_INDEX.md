# HTW-ROS-STD-001 实施索引

| 规范章节 | 目录/服务 | 说明 |
| --- | --- | --- |
| §2.2 九进程 | [`processes/`](../../processes/) | Process Manifest JSON |
| §2.3 进程交付 | [`deployment/`](../../deployment/) | 端口与启动配置 |
| §3 接口体系 | [`interfaces/`](../../interfaces/) | C++ 公共字段、Proto、Contract 索引 |
| **HTTP 整合** | [`docs/HTWOS_HTTP_API_REFERENCE.md`](../HTWOS_HTTP_API_REFERENCE.md) | 全栈 REST 单文档索引（分册原文保留） |
| §4 Task | `services/task_service_cpp` | [`docs/task_service/`](../task_service/) |
| §5 Skill | `services/skill_service/cxx` | |
| §6 Capability | `services/capability_service_cpp` | [`docs/capability_service/`](../capability_service/) |
| §7 HAL | `hal/` + `services/provider_service/cxx` | |
| §8 Model | `services/model_runtime_cpp` | [`docs/model_runtime/`](../model_runtime/) |
| §11 Safety | `services/control_service_cpp` | [`docs/control_service/`](../control_service/) |
| §13 Data | `services/data_service_cpp` | |
| §15 七大 Contract | [`interfaces/contracts/`](../../interfaces/contracts/) | |
| §16 验收 | [`docs/test/V1_ACCEPTANCE_MATRIX.md`](../test/V1_ACCEPTANCE_MATRIX.md) | |
| §17 工程布局 | 本仓库根目录 | `interfaces/`、`processes/`、`services/`、`tests/`、`docs/` |
| 编译与测试 | [`docs/development/BUILD_AND_TEST.md`](../development/BUILD_AND_TEST.md) | 环境、ctest、联调 IT-01～10 |
| 可拔插联调 | [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json) | [`scripts/integration/`](../../scripts/integration/) |
| 架构门禁 | [`scripts/architecture/check_dependency_whitelist.py`](../../scripts/architecture/check_dependency_whitelist.py)、[`check_design_alignment.py`](../../scripts/architecture/check_design_alignment.py) | 开发.md §九；《设计思路》对齐见 [`DESIGN_ALIGNMENT_GAP.md`](../implementation/DESIGN_ALIGNMENT_GAP.md) |
| 治理基线 | [`docs/architecture/`](../architecture/)、[`AGENTS.md`](../../AGENTS.md) | 开发.md §十三 |
| 联调验收 | [`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md) | IT-01～IT-16 |