# Capability Service 测试范围与验收标准

| 文档版本 | 0.2.0 |
| --- | --- |
| 关联服务版本 | C++ **0.2.0-cpp**（契约主实现）；Python **0.1.0**（演示，未对齐 §3.5） |
| 最后执行日期 | 2026-12-07 |
| 全栈集成 | IT-08（[`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md)） |
| Python 测试 | `cd services/capability_service && pip install -r requirements.txt && pytest -q` |
| C++ 测试 | `cd services/capability_service_cpp && cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure` |

## 1. 测试目标

验证 **G7 Capability API 门面**在 MVP 范围内行为符合：

- 能力可发现、可查询完整 Manifest；
- 调用链具备权限校验、输入校验、幂等、降级可见与健康门控；
- 调用态可查询、可取消（终态幂等）；
- 运行时健康可观测。

## 2. 测试范围（In Scope）

| 编号 | 模块 | 场景 |
| --- | --- | --- |
| TS-01 | Runtime | `/v1/runtime/health` 返回服务名、版本、能力数量 |
| TS-02 | List | 按 `category` 过滤列表 |
| TS-02b | List | `only_healthy` 过滤不健康能力 |
| TS-03 | Get | 存在/不存在能力 Manifest |
| TS-04 | Get | Manifest 含 Skill 挂起契约字段 |
| TS-05 | Invoke | 授权调用方成功 + 结构化 output |
| TS-06 | Invoke | 未授权调用方 403 |
| TS-07 | Invoke | 缺必填字段 400 |
| TS-08 | Invoke | `idempotency_key` 重复返回同一 invocation_id |
| TS-09 | Invoke | DEGRADED 状态返回 `capability_level=DEGRADED` |
| TS-10 | Invoke | `health_ok=false` 阻断调用 503 |
| TS-11 | Invocation | GetInvocation 查询 |
| TS-12 | Invocation | CancelInvocation 幂等 |
| TS-13 | Provider | Register + Health 上报 |

## 3. 不在范围（Out of Scope）

- Atlas G3 Provider 注册/发现集成测试；
- 真实硬件 / ROS2 / HAL 执行；
- 完整 JSON Schema 校验引擎；
- 并发压测、持久化、多实例一致性；
- 安全渗透与 IAM 联邦登录。

## 4. 用例与结果矩阵

| 用例 ID | 测试函数 | 对应 TS | 预期 | 结果 |
| --- | --- | --- | --- | --- |
| TC-01 | `test_runtime_health` | TS-01 | 200 OK | PASS |
| TC-02 | `test_list_capabilities_filter_category` | TS-02 | Navigation 仅 1 条 | PASS |
| TC-03 | `test_get_capability_not_found` | TS-03 | 404 + error_code | PASS |
| TC-04 | `test_get_capability_manifest_fields` | TS-04 | suspend_points 正确 | PASS |
| TC-05 | `test_invoke_success_planner` | TS-05 | SUCCEEDED + output | PASS |
| TC-06 | `test_invoke_permission_denied` | TS-06 | 403 | PASS |
| TC-07 | `test_invoke_invalid_input_missing_required` | TS-07 | 400 | PASS |
| TC-08 | `test_invoke_idempotency` | TS-08 | 相同 invocation_id | PASS |
| TC-09 | `test_get_invocation` | TS-11 | 200 记录完整 | PASS |
| TC-10 | `test_cancel_invocation_idempotent` | TS-12 | 可重复 cancel | PASS |
| TC-11 | `test_register_and_health_degrade` | TS-09/10/13 | 降级可见 + 不健康阻断 | PASS |
| TC-12 | `test_list_only_healthy` | TS-02b | 不健康项被过滤 | PASS |

## 5. 验收标准（Acceptance Criteria）

| 编号 | 标准 | 度量 |
| --- | --- | --- |
| AC-01 | Capability API 五接口均可调用且符合文档 | 接口测试通过率 **100%** |
| AC-02 | 非法输入、无权限、能力不可用时返回文档约定 `error_code` | 相关用例 100% 通过 |
| AC-03 | Invoke 响应必须携带结构化 `output`，禁止仅返回非结构化文本 | TC-05 断言通过 |
| AC-04 | Provider 降级时 `capability_level=DEGRADED` 且含 `degraded_reason` | TC-11 断言通过 |
| AC-05 | 全量自动化用例通过率 ≥ **100%**（MVP 门槛：12/12） | pytest 汇总 |
| AC-06 | 提供可重复的本地测试命令与范围说明 | 本文档 + `API.md` |

## 6. 最近执行记录

> 由 CI 或本地 `pytest` 后更新下表。

| 执行时间 | 通过 | 失败 | 跳过 | 通过率 |
| --- | --- | --- | --- | --- |
| 2026-12-07（Python） | 12 | 0 | 0 | **100%** |
| 2026-12-07（C++） | 7（用例已实现） | — | — | 待安装 **MSVC Build Tools** 或 **MinGW-w64 + Ninja** 后执行 `scripts/build_and_test.ps1` |