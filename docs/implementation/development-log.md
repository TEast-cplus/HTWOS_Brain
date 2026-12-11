# 开发日志

## 2026-12-09

- **时序图 01 对齐**：独立 M0/CM/MM 进程；P02 AgentRuntime；Task→`/v1/agent/start`；`intent.understand.v1` 推理路径；`test-seq01`。
- **时序图 02**：Skill/Cap/Provider 事件 + `execution-chain`；`provider_bridge`；`test-seq02`。
- **修复 seq02**：`skill.executor` 权限 + `E-SKILL-0522` 映射，避免 Skill 进程 terminate。
- **SEQ01 文档**：`SEQ01_GATEWAY_FLOW.md`；Gateway/Task 创建与状态代理修复。
- **Linux 编译**：`build_linux.sh` / `htwos.sh build` — x86_64 → `native`/`build/`；RK3588 → `build-rk3588/`；x86 打板包自动 `--cross`。
- **Linux 启停**：`start_stack.sh` 默认不编译、x86 `--native`；`HtwosFetchDeps` 离线 vendor。

## 2026-12-08

- **OBS**：链路日志三分法（HTTP 请求 / HTTP 响应 / 内部）；`logs/{服务}/` 按小时文件、500MB 轮转、30 天保留；UTF-8 编译与输出。
- **Task 0.3.1**：`status` 崩溃修复、HTTP 访问日志、冒烟 18 项、`smoke_api.ps1`；MinGW/CMake 可编译验证。
- **GAP**：新增《设计思路》↔ 工程缺口表与 `check_design_alignment.py`；同步 `interfaces/proto` 十域 proto。
- **M1**：`INTERRUPTED`、`reportSafetyIncident`、`POST /v1/tasks/{id}/safety_incident`。
- **M7**：`action_arbitration`、`POST /v1/actions/arbitrate` 与单元测试。

## 2026-12-07

- **G0**：建立架构基线、模块职责、AGENTS.md、Cursor 基线规则、依赖白名单脚本。  
- **M2**：`task_service_cpp` 编排器对接 P02/P03/P08；联调 IT-11/IT-12。  
- **M3**：Skill Runtime 增加 Capability HTTP 客户端（`HTWOS_CAPABILITY_URL`）；IT-13。  
- **M3-02**：Gateway E2E IT-14；代理超时 120s。  
- **M4**：`action_pipeline`（adapt/validate/时效/limited）；IT-15/16；Task 编排 Action Chunk 带 `issued_at`。