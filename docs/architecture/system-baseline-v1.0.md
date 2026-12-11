# HTWOS Robot OS 架构基线 V1.0（冻结）

| 文档版本 | 1.0.0 |
| --- | --- |
| 状态 | **APPROVED（开发约束）** |
| 上位依据 | `docs/design/HTWOS架构基线冻结与开发治理规范.doc`、`docs/design/开发.md`、HTW-ROS-STD-001 |
| 变更 | 须经 ADR + 评审；禁止在功能 PR 中静默修改 |

## A 级：架构不变量

| ID | 决策 | 约束 |
| --- | --- | --- |
| AR-001 | Robot OS 为平台基础软件 | Robot AI Runtime 为其上智能任务运行子系统 |
| AR-002 | 逻辑服务与进程分离 | 九进程（P01～P09）≠ 全部逻辑服务数量 |
| AR-003 | Task 唯一状态所有者 | 仅 Task Service 写入 Task 状态机 |
| AR-004 | Agent/Intelligence 只做规划 | 不维护第二套 Task 状态机 |
| AR-005 | Skill 与 Capability 分离 | Skill 编排行为；Capability 为能力契约 |
| AR-006 | Provider 与 Contract 分离 | Provider 为 Capability 的实现方 |
| AR-007 | Model Runtime 独立 | 模型生命周期不由 Router 重复实现 |
| AR-008 | Device 经统一 HAL/Provider | 上层不直连接厂商 SDK |
| AR-009 | P08 拥有物理动作最终授权 | 不得绕过 Control/Safety 直驱本体 |
| AR-010 | Python Worker 进程隔离 | 不污染实时控制核心 |
| AR-011 | ROS 2 经 Adapter | Runtime 核心不绑定 ROS 实现 |
| AR-012 | 云端不承担本地安全闭环 | 断网时端侧安全与核心运行能力保持 |

## B 级：公共契约（版本化变更）

七大 Contract：Process、C++ Interface、Capability、Skill、Model、Action、Safety。  
索引：[`interfaces/contracts/README.md`](../../interfaces/contracts/README.md)。

## C / D 级

- **C**：模块内部类、算法、缓存——可重构，须过测试且不越权依赖。  
- **D**：生成代码、第三方、BSP——禁止无依据手改。

## 运行时主路径（V1.0 目标）

```
Gateway → Task → Intelligence(规划) → Skill → Capability → Action(校验) → Safety/Control
```

当前工程映射见 [`docs/standards/V1_IMPLEMENTATION_INDEX.md`](../standards/V1_IMPLEMENTATION_INDEX.md)。

## 依赖白名单（逻辑）

```
robot-gateway → task_service_cpp
robot-intelligence → task / model / capability（HTTP 契约，非嵌入）
robot-skill-runtime → capability / model-runtime / control（执行期）
robot-capability → provider_service
robot-control → action + safety
```

自动化检查：[`scripts/architecture/check_dependency_whitelist.py`](../../scripts/architecture/check_dependency_whitelist.py)。