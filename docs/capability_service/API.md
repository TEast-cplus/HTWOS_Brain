# Capability Service 接口文档（Robot OS V1.0 §3 / §8）

| 属性 | 内容 |
| --- | --- |
| 服务 | `capability_service`（**SVC-401** Registry + **SVC-402** Router MVP） |
| 契约依据 | 《Robot OS V1.0 核心契约设计规范》**第三章 Capability**、**§8 接口清单** |
| 实现 | **C++ 主实现**：[`services/capability_service_cpp`](../../services/capability_service_cpp) |
| 协议 | HTTP/JSON，`/v1` |
| 默认端口 | `8077`（`CAPABILITY_HTTP_PORT`） |
| 契约版本 | `capability@1.0.0` |
| 服务版本 | C++ `0.2.0-cpp` |

## 1. 职责与边界

- **Registry**：保存 Capability Manifest 元数据（§3.2），不含 ROS topic / DDS 等实现私有字段。
- **Discovery**：`GET /v1/capabilities` 按 domain、QoS、call_mode 等过滤。
- **Routing**：`POST /v1/capabilities/{id}/route` 执行 §3.6 六步路由 MVP（单 Provider/能力）。
- **Invoke**：`POST /v1/capabilities/{id}/invoke` 经路由 + 权限 + Schema 校验后 Mock 执行。
- **不负责**：Provider 真机驱动（见 Provider Service）、rt_control 高频通道（须进程内 / 共享内存）。

## 2. 错误体（§0.6 + §3.7）

```json
{
  "error": {
    "domain": "CAP",
    "code": "E-CAP-1004",
    "numeric": 1004,
    "retryable": false,
    "detail": "权限不足"
  },
  "error_code": "PERMISSION_DENIED",
  "message": "权限不足",
  "details": { "capability_id": "navigation.goto" }
}
```

| E-CAP | HTTP | retryable | 说明 |
| --- | --- | --- | --- |
| E-CAP-1001 | 400 | 否 | 契约版本不兼容 / 不可路由 |
| E-CAP-1002 | 400 | 否 | 输入 Schema 不匹配 |
| E-CAP-1003 | 503 | 是 | 无可用实现 / Provider 非 ready |
| E-CAP-1004 | 403 | 否 | 权限不足 |
| E-CAP-1005 | 400 | 否 | 坐标系不满足 |
| E-CAP-1006 | 504 | 是 | QoS deadline 违约 |
| E-CAP-1007 | 409 | 是 | 并发互斥 |
| E-CAP-1008 | 400 | 否 | 执行环境不匹配 |
| E-CAP-1009 | 503 | 是 | 流中断 |
| E-CAP-0404 | 404 | 否 | 能力或调用不存在 |

## 3. Manifest 字段（§3.2 摘要）

| 字段 | 说明 |
| --- | --- |
| `capability_id` | `{domain}.{action}`，如 `navigation.goto` |
| `contract_version` | 默认 `1.0.0` |
| `call_mode` | `sync` / `async_handle` / `stream` |
| `qos_class` | `rt_control` / `fast` / `cognitive` / `offline` |
| `idempotent` | 是否幂等 |
| `permissions` | 如 `navigation.execute` |
| `routable` | 是否可被路由（AC-C-01 版本不兼容时为 false） |
| `provider_id` | 如 `nav2_provider@rk3588-01` |

内置 **§3.5 冻结 12 项**：`camera.capture`、`vision.object_detection`、`vision.scene_understanding`、`speech.asr`、`speech.tts`、`localization.get_pose`、`navigation.goto`、`manipulation.plan_grasp`、`motion.execute_trajectory`、`policy.vla_infer`、`gripper.set`、`world.predict_state`。

## 4. 接口一览

### 4.1 GET `/v1/health`（兼 `/v1/runtime/health`）

```json
{
  "status": "ok",
  "service": "capability_service",
  "version": "0.2.0-cpp",
  "contract": "capability@1.0.0",
  "capability_count": 12,
  "active_invocation_count": 0
}
```

### 4.2 GET `/v1/capabilities`

**Query**：`domain`、`provider_id`、`status`、`call_mode`、`qos_class`、`only_healthy`、`only_routable`

**响应**：`{ "items": CapabilitySummary[], "total": number }`

### 4.3 GET `/v1/capabilities/{capability_id}`

返回完整 Manifest。

### 4.4 POST `/v1/capabilities`

Provider/工具注册 Manifest。`contract_version` major ≠ 1 时 **`routable=false`**（AC-C-01）。

### 4.5 POST `/v1/capabilities/{id}/route`

**Body**

```json
{
  "caller_id": "skill.executor",
  "skill_instance_id": "sk-navigate_to-0001",
  "execution_env": "simulation",
  "required_contract_major": 1
}
```

**响应 200 / 4xx**：`routable`、`provider_id`、`steps_passed[]`、`block_code`

### 4.6 POST `/v1/capabilities/{id}/invoke`

**Body**：`caller_id`、`input`、`idempotency_key`、`execution_env`、`deadline_ms` …

**响应**：`invocation_id`、`provider_id`、`status`、`capability_level`、`output`

### 4.7 POST `/v1/capabilities/{id}/health`

Provider 健康上报。

### 4.8 GET `/v1/invocations/{id}` | POST `.../cancel`

查询 / 取消调用（`async_handle` 句柄与取消语义 MVP）。

## 5. 调用方权限（MVP）

| caller_id | 权限集 |
| --- | --- |
| `skill.executor` / `planner.executor` | §3.5 全部执行类权限 |
| `speech.only` | `speech.execute` |
| 其他 | 无（Invoke/Route 返回 E-CAP-1004） |

## 6. 构建与测试

```powershell
cd services/capability_service_cpp
.\scripts\format.ps1
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

测试范围见 [`TEST_SCOPE.md`](./TEST_SCOPE.md)。