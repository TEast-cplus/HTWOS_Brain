# HTWOS_Brain

机器人大脑（HTWOS Brain）工程与规范仓库，对齐 **[HTW-ROS-STD-001](docs/Robot%20OS%20V1.0%20建设规范与验收标准.md)**（Robot OS V1.0 建设规范与验收标准）。

## 工程布局（§17）

| 目录 | 说明 |
| --- | --- |
| [`interfaces/`](interfaces/) | C++ 公共字段、Protobuf、七大 Contract 索引 |
| [`processes/`](processes/) | P01–P09 Process Manifest |
| [`deployment/`](deployment/) | 默认端口与部署配置 |
| [`services/`](services/) | 逻辑服务 C++20 实现 |
| [`docs/standards/`](docs/standards/) | 规约实施索引 |
| [`docs/test/`](docs/test/) | V1.0 验收矩阵 |

## 进程 ↔ 服务（§2.2）

| 进程 ID | 名称 | 服务路径 | 默认端口 |
| --- | --- | --- | --- |
| P01 | robot-gateway | [`gateway_service_cpp`](services/gateway_service) | 8080 |
| P02 | robot-intelligence | [`intelligence_service_cpp`](services/intelligence_service) | 8091 |
| P03 | robot-skill-runtime | [`skill_service/cxx`](services/skill_service/cxx) | 8301 |
| P04 | robot-capability | [`capability_service_cpp`](services/capability_service) | 8077 |
| P05 | model-runtime | [`model_runtime_cpp`](services/model_runtime) | 8092 |
| P06 | robot-communication | [`communication_service_cpp`](services/communication_service) | 8093 |
| P07 | robot-data | [`data_service_cpp`](services/data_service) | 8097 |
| P08 | robot-control | [`control_service_cpp`](services/control_service) | 8095 |
| P09 | robot-platform | [`platform_service_cpp`](services/platform_service) | 8090 |
| — | task（经 Gateway 暴露） | [`task_service_cpp`](services/task_service) | 8089 |
| — | Provider / HAL | [`provider_service/cxx`](services/provider_service/cxx) | 8401 |

Python 参考实现：`capability_service`、`task_service`。

## 编译与测试

**详细步骤（环境、单服务、全栈联调、排错）：** [`docs/development/BUILD_AND_TEST.md`](docs/development/BUILD_AND_TEST.md)

一键编译启动（类 FreeSWITCH：`htwos.modules.conf` + 命令行 `load`）：

```powershell
cd e:\HTWOS_brain
.\htwos.ps1 run
.\htwos.cmd stop
```

**Linux RCU（RK3588 / RDK S100 / RDK S600）：** [`docs/development/BUILD_ARM_RCU.md`](docs/development/BUILD_ARM_RCU.md)

```bash
chmod +x htwos.sh scripts/integration/*.sh
./htwos.sh build-rk3588          # 或 build-rdks100 / build-rdks600
./htwos.sh run --rcu rk3588
```

集成测试：`.\scripts\integration\run_integration_tests.ps1 -StartStack -StopAfter`

可拔插规则：[`docs/standards/PLUGGABLE_DEVELOPMENT.md`](docs/standards/PLUGGABLE_DEVELOPMENT.md) · 清单 [`deployment/plugins.manifest.json`](deployment/plugins.manifest.json) · autoload [`deployment/htwos.modules.conf`](deployment/htwos.modules.conf)

## 文档

- 验收矩阵：[`docs/test/V1_ACCEPTANCE_MATRIX.md`](docs/test/V1_ACCEPTANCE_MATRIX.md)
- Capability / Task：[`docs/capability_service/`](docs/capability_service/) · [`docs/task_service/`](docs/task_service/)
- Gateway / Control / Model：[`docs/gateway_service/`](docs/gateway_service/) · [`docs/control_service/`](docs/control_service/) · [`docs/model_runtime/`](docs/model_runtime/)
