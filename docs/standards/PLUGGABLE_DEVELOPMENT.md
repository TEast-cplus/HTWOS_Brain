# 可拔插式开发规则（HTW-ROS-STD-001 扩展）

**关联：** ARCH-005 能力可替换、§2.2 逻辑服务与进程分离、§6 Provider 替换。

## 1. 原则

| 编号 | 规则 | 说明 |
| --- | --- | --- |
| PLUG-001 | **清单驱动** | 进程启停与 **cmake 构建目录** 仅依赖 [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)（含 `cmake_project`），禁止在脚本中硬编码全量路径列表。 |
| PLUG-008 | **类 FreeSWITCH 加载** | 默认 autoload 见 [`deployment/htwos.modules.conf`](../../deployment/htwos.modules.conf)（`load`/`noload`）；命令行 `-Load`/`-NoLoad`/`-Only` 覆盖；入口 [`htwos.ps1`](../../htwos.ps1)。 |
| PLUG-009 | **Protobuf 唯一消息源** | 领域类型以 [`interfaces/proto`](../../interfaces/proto) 为准；C++ 用 [`htwos/contract/`](../../interfaces/cpp/include/htwos/contract/)；禁止 services 内第二套同义 struct。 |
| PLUG-002 | **可禁用** | 每个插件含 `enabled`；联调可只拉起子集，集成测试对 `optional: true` 的插件跳过失败。 |
| PLUG-003 | **路径可覆盖** | 环境变量 `HTWOS_EXE_<PLUGIN_ID>`（如 `HTWOS_EXE_PLATFORM`）优先于 `executable_candidates`。 |
| PLUG-004 | **契约稳定** | 替换实现时保持 HTTP 路径、`contract` 字段与错误域不变；仅改 `executable` 或 Provider 后端。 |
| PLUG-005 | **依赖显式** | `depends_on` 引用 `plugin_id`；启动顺序由拓扑排序，不隐式 `Sleep`。 |
| PLUG-006 | **无编译耦合** | 跨服务集成通过 HTTP/gRPC（后续）与共享 [`interfaces/`](../../interfaces/) 类型；服务目录之间不得 `add_subdirectory` 交叉链接业务库。 |
| PLUG-007 | **Platform 观测** | P09 通过 `processes/*.json` 发现逻辑进程；插件启停与 Manifest 健康 URL 一致。 |

## 2. 新增/替换插件流程

1. 在 `deployment/plugins.manifest.json` 增加条目（`plugin_id`、`process_id`、`health_path`、候选二进制路径）。
2. 在 `processes/` 增加或更新 Process Manifest（若为新进程）。
3. 在 `deployment/ros_v1_ports.json` 登记端口（若变更）。
4. 更新该服务 `CHANGELOG.md` / `TEST_SCOPE.md` 及 [`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md) 用例矩阵。
5. 运行 `scripts/integration/run_integration_tests.ps1` 验证。

## 3. 替换 Provider / 能力实现

- Capability：同 `capability_id` + 兼容 `contract_version` 下替换 Provider，见 `capability_service_cpp` 路由测试。
- HAL：同设备契约下替换 `services/provider_service/cxx` 内 Provider，上层 Skill 不修改。
- 模型：`model_runtime_cpp` 注册新 `model_id` 或同 ID 新版本，须带 `model_hash`（MODEL-012）。