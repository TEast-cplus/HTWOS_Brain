# Skill Service 版本履历

本文记录 `skill_service` 相对《Robot OS V1.0 核心契约设计规范》第二章的实施与文档变更。

## [0.2.4] - 2026-12-09

### 新增

- Skill Manifest **`recognize_target`**（识别目标）：`vision.target_recognition` + 可选 `cognition.vlm_infer` / `policy.vla_infer`。
- 与既有 **`navigate_to`**、**`grasp_object`**、**`observe_scene`** 组成 seq01 默认技能集；`grasp_object` 轨迹能力契约对齐 `1.0.0`。

## [0.2.3] - 2026-12-09

### 新增

- **时序图 02**：`HTWOS_EVENT_BUS_URL` 发布 `skill.accepted|started|progress|completed`。
- 错误码表：**E-SKILL-0520**（客户端禁用）、**0521**（不可达）、**0522**（Capability 失败）。

### 修复

- Capability HTTP：`caller_id=skill.executor`，`skill_instance_id` 为 `sk-*` 实例（修复 **E-CAP-1004** 与异步线程崩溃）。
- Capability 上游错误映射为 **E-SKILL-0522**（detail 保留 `E-CAP-*` 文本），不再 `throw` 非 SKILL 码。

## [0.2.2] - 2026-12-07

### 新增

- 接入全栈可拔插清单：插件 `skill`（P03），[`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)。
- 联调集成用例 **IT-10**（[`docs/integration/TEST_SCOPE.md`](../../docs/integration/TEST_SCOPE.md)）。
- C++ Skill Runtime 经 `HTWOS_CAPABILITY_URL` 对 Manifest `required_capabilities` 执行 `invoke`（AR-005）；**IT-13**。

---

## [0.2.1] - 2026-12-07

### 变更

- C++ 全量对齐 `rules/hantewin-cpp-*`：命名（小驼峰 / `m_`）、include guard、文件头与 Doxygen。
- 新增 `cxx/.clang-format`、`cxx/scripts/format.ps1`。

## [0.2.0] - 2026-12-07

### 新增

- **C++20 实现**：`services/skill_service/cxx/`（CMake + nlohmann/json + cpp-httplib + GTest）。
- 与 Python 版对齐的五条 REST 接口、`SkillRegistry`、`SkillRuntime` 十四态状态机。
- GTest 用例：`test_state_machine`、`test_registry`、`test_runtime`（见 `cxx/README.md` 构建说明）。

### 说明

- 目标运行时：`skill_service` 可执行文件（默认端口 8301，可用 `--port` 覆盖）。
- Manifest 与 Python 共用 `data/manifests/`；环境变量 `HTWOS_SKILL_MANIFEST_DIR` 覆盖路径。

## [0.1.0] - 2026-12-07

### 新增

- 基于 FastAPI 的 Skill 管理面服务，映射契约 **§2.6** 五条 REST 接口：
  - `GET /v1/skills`
  - `GET /v1/skills/{skill_name}`
  - `POST /v1/skills/{skill_name}/instances`
  - `GET /v1/skills/instances/{id}`
  - `POST /v1/skills/instances/{id}/cancel`
- 本地 **Skill Registry** 启动加载 `data/manifests/`，执行期离线可读（对齐 AC-S-02）。
- Manifest 注册校验：必填字段、`test_hooks` 存在、recovery 末步 `escalate_to_agent`（AC-S-01）。
- 技能实例 **14 态**状态机骨架与非法迁移拒绝（E-SKILL-0420）。
- 输入 JSON Schema 校验（E-SKILL-0501）、前置/后置条件占位求值（0502/0508）。
- 多策略选择及 VLA 不可用回退 `traditional_grasp`（AC-S-05）。
- 错误码域 SKILL：E-SKILL-0501～0511、0403、0404、0420。
- 内置 MVP 技能 Manifest：`observe_scene`、`navigate_to`、`grasp_object`。
- 文档：`docs/API.md`、`docs/TEST_SCOPE.md`。
- 自动化测试 15 例，`pytest` 报告见 `reports/`。

### 变更记录说明

| 变更项 | 契约章节 | 说明 |
|---|---|---|
| HTTP 管理面先行 | §2.6、§8 | C++ `ISkill` 生命周期接口预留为后续 Runtime 进程内实现；当前以 HTTP 暴露契约等价语义 |
| `_preconditions` / `_postconditions` 输入扩展 | §2.5 | 联调与测试用内部字段，用于 Mock 世界状态；正式版由 World State 服务注入 |
| `X-Auth-Scope` 简化鉴权 | §7.3 | 待与统一 API Gateway 令牌校验对接 |

### 未实现（计划）

- 与 Task Service 的技能编排联动、事件总线（§7.2 `SkillStarted` / `SkillFailed`）。
- Capability Router 真实租约与 Provider 调用。
- gRPC 双栈与 OpenAPI 由 Schema 自动生成。
- Safety Guard 联锁（E-SKILL-0510 现为可注入测试桩）。

### 契约对齐版本

| 文档 | 版本 |
|---|---|
| Robot OS 六组核心契约 | V1.0-draft（2026-12-04） |
| 本服务 contract_version | skill@1.0.0 |