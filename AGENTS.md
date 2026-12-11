# HTWOS Robot OS — 工程指令

本仓库实现 **Robot OS（平台）** 与 **Robot AI Runtime（智能任务子系统）**。日常功能开发**不得**自行重定义架构。

## 强制阅读顺序

修改代码前阅读：

1. [`docs/architecture/system-baseline-v1.0.md`](docs/architecture/system-baseline-v1.0.md)
2. [`docs/architecture/module-ownership.md`](docs/architecture/module-ownership.md)
3. [`docs/HTWOS_HTTP_API_REFERENCE.md`](docs/HTWOS_HTTP_API_REFERENCE.md)（整合索引）及 [`interfaces/contracts/README.md`](interfaces/contracts/README.md)
4. [`docs/implementation/current-sprint.md`](docs/implementation/current-sprint.md)
5. [`docs/implementation/DESIGN_ALIGNMENT_GAP.md`](docs/implementation/DESIGN_ALIGNMENT_GAP.md)（《设计思路》↔ 工程缺口）
6. 相关源码与测试

## 架构不变量（摘要）

- Task 状态唯一所有者：`task_service_cpp`
- Skill 与 Capability 分离；Provider 实现 Capability
- 物理动作须经 P08 Control（Action + Safety）
- Model 推理须经 Model Runtime
- 无 ADR 不得变更：进程边界、公共 Contract、状态机、安全链路

## 开发工作流

1. 分析现状与复用点  
2. 输出方案（范围、接口、测试、架构影响）  
3. 小步实现  
4. 运行相关测试并记录**实际结果**  
5. 更新 CHANGELOG / 实施索引 / `development-log.md`

细则见 [`docs/design/开发.md`](docs/design/开发.md)。