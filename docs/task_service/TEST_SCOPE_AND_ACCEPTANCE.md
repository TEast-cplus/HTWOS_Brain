# Task Service 测试范围与验收标准

**全栈集成：** Gateway 代理创建任务 **IT-05**（[`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md)）

**服务版本：** 0.1.0  
**测试执行日期：** 2026-12-07  
**测试入口：** `services/task_service/tests/`  
**执行命令：**

```powershell
Set-Location e:\HTWOS_brain\services\task_service
py -3 -m pytest tests -v --junitxml=test-results.xml
```

---

## 1. 验收结论（摘要）

| 指标 | 目标 | 实测 |
|------|------|------|
| 功能用例数 | ≥ 10 | **11** |
| 通过数 | 全部通过 | **11** |
| **通过率** | **100%** | **100%**（11/11） |
| 阻断缺陷 | 0 | **0** |

**验收判定：** ✅ **通过**（满足 MVP 任务管理验收项：创建、查询、取消、完成、状态可追踪、Agent 计划注入、校验拒绝、事件可观测）

对齐依据：《Robot AI Runtime 详细设计与 MVP 实施规范》§18 任务管理 / 状态管理 / 云端观测（事件字段）。

---

## 2. 测试范围

### 2.1 In Scope（本版本）

| 编号 | 范围模块 | 说明 |
|------|----------|------|
| TS-01 | 健康检查 | `/v1/health` |
| TS-02 | 任务提交 | 带 steps 正常闭环至 `COMPLETED` |
| TS-03 | 任务查询 | 详情、状态、列表 |
| TS-04 | 幂等 | `idempotency_key` 重复提交 |
| TS-05 | 404 语义 | 不存在任务的错误信封 |
| TS-06 | Agent 计划 | 无 steps → `PLANNING` → `/plan` → 完成 |
| TS-07 | 校验拒绝 | 非法 `dependencies` → `REJECTED` |
| TS-08 | 取消 | 运行中取消；终态取消 409 |
| TS-09 | 暂停/恢复 | `RUNNING` ↔ `PAUSED` |
| TS-10 | 事件 | `task.created` / `task.completed` 等 |
| TS-11 | 超时 | `deadline_ms` → `TIMED_OUT`（状态机单测） |

### 2.2 Out of Scope（后续版本）

- 真实 Skill 执行耗时与失败重试
- Safety Policy 拒绝与急停链路
- 多机器人并发优先级排序压力测试
- 持久化、MQTT 上云、24h 稳定性
- gRPC/Protobuf 二进制契约

---

## 3. 用例与结果明细

| 用例 ID | 测试类/方法 | 预期 | 结果 |
|---------|-------------|------|------|
| TC-01 | `TestTaskSubmitAndQuery::test_health` | 200 + service 名 | PASS |
| TC-02 | `test_submit_get_status_list` | 201 + COMPLETED + 可查 | PASS |
| TC-03 | `test_idempotency` | 相同 task_id | PASS |
| TC-04 | `test_not_found` | 404 + TASK_NOT_FOUND | PASS |
| TC-05 | `test_planning_without_steps_then_attach_plan` | plan 后 COMPLETED | PASS |
| TC-06 | `test_reject_invalid_dependency` | REJECTED | PASS |
| TC-07 | `test_cancel_while_running` | CANCELLED | PASS |
| TC-08 | `test_cancel_completed_conflict` | HTTP 409 | PASS |
| TC-09 | `test_pause_and_resume` | PAUSED → RUNNING | PASS |
| TC-10 | `test_events_emitted` | 含 task.created/completed | PASS |
| TC-11 | `test_deadline_timeout` | TIMED_OUT | PASS |

---

## 4. 验收标准（可签字项）

下列条件 **全部满足** 视为 Task Service 0.1.0 验收通过：

1. **API 完整性：** `API.md` 中列出的端点均可调用且语义一致。
2. **状态机：** 提交、计划注入、取消、暂停/恢复、拒绝、超时状态与文档一致。
3. **契约追踪：** 响应携带或可关联 `trace_id`；错误响应符合统一信封。
4. **可观测：** 任务生命周期产生规范 `task.*` 事件。
5. **自动化测试：** 本文件 §3 全部 PASS，通过率 **100%**。
6. **回归：** `test-results.xml` 可无错误生成（CI 预留）。

---

## 5. 最近一次 pytest 输出（摘录）

```
collected 11 items
tests\test_task_api.py ..........                                        [ 90%]
tests\test_task_state_machine.py .                                       [100%]
============================== 11 passed in 0.08s ==============================
```

JUnit 报告路径：`services/task_service/test-results.xml`

---

## 6. C++ 实现（task_service_cpp）

| 指标 | 目标 | 说明 |
|------|------|------|
| 单元/调度测试 | 5+ | `tests/test_scheduler.cpp`（含 E-TASK-0402 超时） |
| HTTP 冒烟 | 1+ | `tests/test_http_api.cpp` |
| 构建 | CMake + GTest | 本机需安装 C++20 工具链后执行 `ctest` |

详见 [`services/task_service_cpp/README.md`](../../services/task_service_cpp/README.md)。