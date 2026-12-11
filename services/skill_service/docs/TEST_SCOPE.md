# Skill Service 测试范围与验收标准

## 1. 测试目标

验证 `skill_service` 对《Robot OS V1.0 核心契约设计规范》**第二章 Skill 契约**的可测试条款实现正确，重点覆盖 **§2.6 API**、**§2.8 错误码**、**§2.9 验收断言（AC-S-xx）** 中可在管理面单测/接口测完成的部分。

## 2. 测试范围

| 范围 ID | 模块 | 覆盖内容 | 契约引用 |
|---|---|---|---|
| TS-API-01 | REST | 五接口正常/异常路径、权限头 | §2.6、§7.3 |
| TS-REG-01 | Registry | Manifest 加载、test_hooks 校验 | §2.2、AC-S-01 |
| TS-REG-02 | Registry | 离线缓存读取 | AC-S-02 |
| TS-SM-01 | StateMachine | 合法/非法迁移 | §2.4 |
| TS-RT-01 | Runtime | 实例创建、后置条件、Teardown | §2.3、AC-S-04、AC-S-06 |
| TS-RT-02 | Runtime | VLA 策略回退 | AC-S-05 |
| TS-RT-03 | Runtime | after_chunk 取消 | AC-S-07 |
| TS-ERR-01 | Errors | E-SKILL-0501/0403/0404/0508 | §2.8 |
| TS-INT-01 | 全栈联调 | `GET /v1/health`（插件 skill，P03） | IT-10 |

### 不在本期自动化范围（需集成环境）

| 断言 | 原因 |
|---|---|
| AC-S-03 同实例并发 Start | 需进程内 Skill Scheduler 与双线程 Start 注入 |
| AC-S-08 L4 escalate 事件 | 依赖 Event Service / Agent |
| 全量 E-SKILL-0506～0511 | 需 Capability / Safety 联调 |

## 3. 测试用例矩阵

| 用例 ID | 用例名称 | 类型 | 对应用例函数 |
|---|---|---|---|
| TC-H-01 | 健康检查 | 接口 | `test_health` |
| TC-API-01 | 列表无权限 403 | 接口 | `test_list_skills_requires_read_scope` |
| TC-API-02 | 列表过滤 | 接口 | `test_list_skills_filtered` |
| TC-API-03 | 查询 Manifest | 接口 | `test_get_manifest` |
| TC-API-04 | 技能不存在 404 | 接口 | `test_get_manifest_not_found` |
| TC-API-05 | 实例化无 invoke 权限 | 接口 | `test_create_instance_requires_invoke` |
| TC-API-06 | 实例化成功至 SUCCEEDED | 接口 | `test_create_instance_success` |
| TC-API-07 | Schema 非法 0501 | 接口 | `test_input_schema_rejected` |
| TC-API-08 | 后置失败不得 SUCCEEDED | 接口 | `test_postcondition_fail_not_succeeded` |
| TC-API-09 | VLA 回退 traditional | 接口 | `test_vla_fallback_traditional` |
| TC-API-10 | 取消实例 | 接口 | `test_cancel_after_chunk` |
| TC-API-11 | 取消无 control 权限 | 接口 | `test_cancel_requires_control_scope` |
| TC-AC-01 | AC-S-01 无 test_hooks | 单元 | `test_ac_s01_missing_test_hooks_rejected` |
| TC-AC-02 | AC-S-02 离线缓存 | 单元 | `test_ac_s02_offline_cache` |
| TC-AC-04 | AC-S-04 Teardown 释放租约 | 单元 | `test_ac_s04_teardown_releases_leases` |

## 4. 验收标准

| 编号 | 标准 | 门槛 |
|---|---|---|
| AC-TEST-01 | 接口测试通过率 | **100%**（当前 15/15） |
| AC-TEST-02 | 契约 API 五端点均可调用 | 全部有自动化用例 |
| AC-TEST-03 | AC-S-01 / 02 / 04 / 05 / 06 / 07 | 有对应用例且通过 |
| AC-TEST-04 | 代码覆盖率（app 包） | ≥ **85%**（当前约 **89%**） |
| AC-TEST-05 | 错误响应格式 | 含 `error.domain=SKILL` 与 `error.code` |

## 5. 最近测试执行结果

| 项目 | 值 |
|---|---|
| 执行时间 | 2026-12-07 |
| 命令 | `py -3 -m pytest tests/ --cov=app --cov-report=term-missing` |
| 用例总数 | 15 |
| 通过 | 15 |
| 失败 | 0 |
| **通过率** | **100%** |
| 覆盖率 | 89% |
| JUnit | `reports/junit.xml` |

## 6. C++ 实现测试（`cxx/tests/`）

| 套件 | 用例数 | 覆盖 |
|---|---|---|
| `test_state_machine.cpp` | 2 | §2.4 非法/合法迁移 |
| `test_registry.cpp` | 3 | AC-S-01、Schema、内置 Manifest |
| `test_runtime.cpp` | 3 | 成功路径、AC-S-05/06、Teardown |

构建并在本地执行（需 C++20 工具链）：

```powershell
cd services/skill_service/cxx
.\scripts\build.ps1
```

验收与 Python 版一致：**用例 100% 通过**后方可标记 C++ 版发布。

## 7. 回归策略

- 契约 Manifest 或 §2.6 路径变更：全量运行 `tests/`。
- 新增技能：补充 `data/manifests/*.json` + 至少 1 条实例化用例。
- 发布前：确认 `CHANGELOG.md` 与 `docs/API.md` 同步更新。