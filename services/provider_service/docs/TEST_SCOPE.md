# Provider Service 测试范围与验收标准

## 1. 测试目标

验证 `provider_service` 对《Robot OS V1.0 核心契约设计规范》**第四章 Provider** 与 **§4.8 HAL** 的可测试条款实现正确，覆盖 **§4.4 生命周期**、**§4.5 租约**、**§4.9 错误码**、**§4.10 验收断言（AC-P-xx）** 中可在单进程/接口测完成的部分。

## 2. 测试范围

| 范围 ID | 模块 | 覆盖内容 | 契约引用 |
|---|---|---|---|
| TS-SM-01 | StateMachine | Registering/Active/Draining 迁移与接单规则 | §4.4 |
| TS-PRV-01 | Manager | 种子 Provider、注册校验、remote fallback | §4.1、§4.7、§4.9 |
| TS-LEASE-01 | Manager | 租约申请、互斥、续租语义 | §4.5 |
| TS-INVK-01 | Manager | Sync Invoke、标定过期 | §4.2、AC-P-05 |
| TS-LC-01 | Manager | Drain 拒绝新租约 | AC-P-04 |
| TS-BODY-01 | Manager | Body Manifest → HAL 设备注册 | §4.6 |
| TS-HAL-01 | HAL | 通道读写、设备缺失、驱动故障 | §4.8、E-HAL |
| TS-API-01 | HTTP | 健康检查、权限、租约+调用链 | §8 管理面 |
| TS-PLUG-01 | 可拔插 | 插件 `provider`（`optional: true`） | [`PLUGGABLE_DEVELOPMENT.md`](../../../docs/standards/PLUGGABLE_DEVELOPMENT.md) |

### 不在本期自动化范围（需集成环境）

| 断言/条款 | 原因 |
|---|---|
| AC-P-01 四类 Provider Schema 完全一致 | 需 golden case + 多实现对照 |
| AC-P-02 kill -9 租约回收 | 需进程崩溃 + MCU 看门狗 |
| AC-P-03 断网导航本地完成 | 需 Nav2 真机与 remote 熔断联调 |
| AC-P-06 跨本体复用技能 | 需 Skill + Router 端到端 |
| async/stream 调用 | 数据面未实现 |

## 3. 测试用例矩阵

| 用例 ID | 用例名称 | 类型 | 对应用例 |
|---|---|---|---|
| TC-SM-01 | Registering→Active | 单元 | `ProviderStateMachine.RegisteringToActive` |
| TC-SM-02 | Active→Draining 接单 | 单元 | `ProviderStateMachine.ActiveToDraining` |
| TC-SM-03 | Draining 在途 | 单元 | `ProviderStateMachine.DrainingInFlight` |
| TC-PRV-01 | 种子列表 | 单元 | `ProviderManager.ListSeedProviders` |
| TC-LEASE-01 | 租约+Invoke | 单元 | `ProviderManager.LeaseAndInvoke` |
| TC-LEASE-02 | 互斥 E-PROV-1805 | 单元 | `ProviderManager.MutexConflict1805` |
| TC-LC-01 | AC-P-04 Drain | 单元 | `ProviderManager.AcP04DrainRejectsNewLease` |
| TC-AC-05 | AC-P-05 标定 | 单元 | `ProviderManager.AcP05Calibration1807` |
| TC-PRV-02 | remote 无 fallback | 单元 | `ProviderManager.RemoteRequiresFallback` |
| TC-BODY-01 | Manifest→HAL | 单元 | `ProviderManager.BodyManifestUpsertHalDevices` |
| TC-HAL-01 | 读写 | 单元 | `HalDeviceManager.ReadWriteRoundTrip` |
| TC-HAL-02 | E-HAL-3501 | 单元 | `HalDeviceManager.UnknownDevice3501` |
| TC-HAL-03 | E-HAL-3502 | 单元 | `HalDeviceManager.DriverFault3502` |
| TC-API-01 | GET /v1/health | 接口 | `ProviderHttp.Health` |
| TC-API-02 | 无权限 403 | 接口 | `ProviderHttp.ListProvidersForbidden` |
| TC-API-03 | 租约+同步调用 | 接口 | `ProviderHttp.LeaseInvokeFlow` |

## 4. 验收标准

| 编号 | 标准 | 门槛 |
|---|---|---|
| AC-TEST-01 | GTest 通过率 | **100%**（16/16） |
| AC-TEST-02 | §3 Provider + §5 HAL 文档端点 | 均有自动化或单元覆盖 |
| AC-TEST-03 | AC-P-04、AC-P-05 | 有对应用例且通过 |
| AC-TEST-04 | 错误响应格式 | 含 `error.domain` 为 `PROV` 或 `HAL` |
| AC-TEST-05 | 发布前文档 | `CHANGELOG.md` 与 `docs/API.md` 已同步 |

## 5. 最近测试执行结果

| 项目 | 值 |
|---|---|
| 执行时间 | 2026-12-07 |
| 命令 | `services/provider_service/cxx/scripts/build.ps1` |
| 用例总数 | 16 |
| 通过 | 待执行 |
| 失败 | 待执行 |
| **通过率** | 目标 **100%**（16/16） |

执行命令：`services/provider_service/cxx/scripts/build.ps1`（需 CMake 3.20+ 与 C++20 工具链）。通过后请将上表更新为实测数字。

## 6. 回归策略

- §4.5 租约或 §4.4 状态机变更：运行全量 `provider_service_tests`。
- 新增 Provider 类型或 HAL 设备类：补充 Manifest 样例 + 至少 1 条租约/通道用例。
- 发布前：更新 `CHANGELOG.md`、`docs/API.md`、本节执行结果表。