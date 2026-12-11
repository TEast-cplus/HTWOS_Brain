# Provider Service 版本履历

本文记录 `provider_service` 相对《Robot OS V1.0 核心契约设计规范》第四章 Provider 与 §4.8 HAL 边界的实施与文档变更。

## [0.2.1] - 2026-12-11

### 新增

- **Hbox 桥接**：环境变量 `HTWOS_HBOX_BRIDGE_URL` 指向板端 HTTP 时，`invokeSync` 将 `navigation.goto` / `localization.get_pose` / `htw_navigate` 转发至 `htw_navigate` 桥接；见 [`docs/integration/HBOX_HTW_NAVIGATE.md`](../../docs/integration/HBOX_HTW_NAVIGATE.md)。

## [0.1.4] - 2026-12-09

### 新增

- 种子 Provider 补全 **`nav2` / manipulation / motion / gripper / vla / speech / world / vlm_remote`**，覆盖抓取链与导航链冻结能力。
- **`model_reserve`**：`invoke/sync` 对 VLA/VLM/目标识别能力 **预留外部模型调用**（日志 + 默认成功；`HTWOS_PROVIDER_TRY_MODEL_INFER=1` 时可试探 P05）。

## [0.1.3] - 2026-12-09

### 新增

- 种子 Provider（对齐 P04 冻结能力）：`camera_provider@rk3588-01`、`vision_provider@rk3588-01`、`localization_provider@rk3588-01`。
- 被 **Capability `provider_bridge`** 经 `POST /v1/leases` + `invoke/sync` 调用（时序图 02）。

## [0.1.2] - 2026-12-07

### 新增

- 插件 `provider`（可选，`optional: true`）纳入联调构建脚本 `scripts/integration/build_stack.ps1`。
- 可拔插规则见 [`docs/standards/PLUGGABLE_DEVELOPMENT.md`](../../docs/standards/PLUGGABLE_DEVELOPMENT.md)。

## [0.1.1] - 2026-12-07

### 变更

- C++ 源码对齐 `HTWOS_brain/rules`（hantewin）：文件头、include guard、小驼峰 API、`m_` 成员、Allman 花括号、`.clang-format`。
- 补充 Doxygen 与关键业务注释（§4.4 状态机、§4.5 租约、§4.8 HAL）。

## [0.1.0] - 2026-12-07

### 新增

- **C++20 实现**：`services/provider_service/cxx/`（CMake + nlohmann/json + cpp-httplib + GTest）。
- Provider Manager REST：**注册 / 查询 / 生命周期（activate、drain、shutdown）/ 健康上报**。
- **租约**：申请、续租、释放；默认 TTL 2 s；互斥组 `E-PROV-1805`。
- **同步 Invoke Mock**：租约校验、`confidence` + 双时间戳占位输出。
- **Body Manifest**：`PUT /v1/bodies`、查询；样例 `wheely-compact-02`。
- **Unified HAL MVP**：设备列表与通道读/写；`E-HAL-3501`～`3503`。
- 内置种子 Provider：`nav2_provider@rk3588-01`、`vision_mock@rk3588-01`、`vlm_remote@edge-01`（含 `fallback_local`）。
- GTest：**状态机、Manager（AC-P-04/05）、HAL、HTTP 集成**。
- 文档：`docs/API.md`、`docs/TEST_SCOPE.md`。

### 变更记录说明

| 变更项 | 契约章节 | 说明 |
|---|---|---|
| HTTP 管理面先行 | §4.2、`IProvider` | 进程内 `IProvider` 接口与插件加载列为下一阶段；HTTP 暴露租约与生命周期等价语义 |
| Invoke 仅 sync Mock | §4.2 | `InvokeAsync` / `OpenStream` 返回 `E-PROV-1804`；待数据面 gRPC/共享内存 |
| HAL 通道 MVP | §4.8 | 内存通道表模拟 CAN/PWM/GPIO；不含真实驱动 |
| `X-Auth-Scope` 简化鉴权 | §7.3 | 待 API Gateway 令牌校验 |

### 未实现（计划）

- Atlas G3 Provider 全生命周期事实源、真实 gRPC 数据面。
- 租约 MCU 看门狗双回收（AC-P-02 需集成测试）。
- 四类 Provider **Schema diff** 等价性自动化（AC-P-01）与 golden case 仓库。
- 标定服务 SVC-614 联动（E-PROV-1807 现为可注入测试桩）。
- remote 熔断后自动切换 `fallback_local` 实例（当前仅熔断状态 + 错误提示）。

### 契约对齐版本

| 文档 | 版本 |
|---|---|
| Robot OS 六组核心契约 | V1.0-draft（2026-12-04） |
| 本服务 contract_version | provider@1.0.0 |