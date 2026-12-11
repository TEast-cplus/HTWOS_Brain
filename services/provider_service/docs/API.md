# Provider Service API 接口文档（Provider Manager + Unified HAL）

| 属性 | 内容 |
|---|---|
| 服务标识 | `provider_service`（SVC-403～SVC-406 / Provider Manager；Unified HAL 设备面） |
| 契约依据 | 《Robot OS V1.0 核心契约设计规范》**第四章 Provider 契约 §4.1～§4.10**、**§4.8 HAL 职责边界** |
| 协议 | HTTP/JSON（进程内 `IProvider` 对齐后续 gRPC） |
| 基础路径 | `/v1` |
| 鉴权 | 请求头 `X-Auth-Scope`：逗号分隔权限列表 |

## 1. 设计原则

- Provider 是**能力实现单位**：同一 `capability_id` 可有 physical / simulation / mock / remote 四类实现（§4.1）。
- **虚实等价性**：输出字段、单位、FrameId、时间戳与错误码语义一致（§4.3）。
- **租约**：独占资源须 `exclusive=true`，默认 TTL **2000 ms**，续租失败视为失能（§4.5）。
- **HAL**：设备枚举与通道读写由 Unified HAL 承担；算法语义与结构化能力输出归属 Provider（§4.8）。
- 错误体遵循 `htwos::contract::ErrorCode`：`domain` + `code` + `retryable` + `detail`（§0.6）。

## 2. 权限

| 权限 | 说明 |
|---|---|
| `app.provider.read` | 列出/查询 Provider、Body Manifest |
| `dev.provider.register` | 注册 Provider、上传 Body Manifest |
| `dev.provider.control` | 生命周期（activate/drain/shutdown）、健康上报 |
| `dev.lease.acquire` | 申请/续租/释放租约、同步调用 |
| `app.hal.read` | 列举 HAL 设备 |
| `dev.hal.access` | HAL 通道读/写 |

## 3. Provider Manager 接口

### 3.1 GET `/v1/health`

**响应 200**

```json
{ "status": "ok", "service": "provider_service", "contract": "provider@1.0.0" }
```

---

### 3.2 GET `/v1/providers`

列出已注册 Provider（内存事实源，MVP）。

**Query**

| 参数 | 类型 | 说明 |
|---|---|---|
| `capability_id` | string | 按能力过滤 |
| `provider_type` | string | `physical` / `simulation` / `mock` / `remote` |
| `phase` | string | `registering` / `active` / `draining` / `unloaded` / `fault` |

**权限**：`app.provider.read` 或 `dev.provider.register`

---

### 3.3 POST `/v1/providers`

注册 Provider；校验通过后进入 `active`，失败 `E-PROV-1806`。

**权限**：`dev.provider.register`

**请求体（必填）**

| 字段 | 类型 | 说明 |
|---|---|---|
| `provider_id` | string | `{name}@{soc}-{seq}` |
| `provider_type` | string | 四类之一 |
| `capability_ids` | string[] | 非空 |
| `fallback_local` | string | **remote 必填**（§4.7） |

**可选**：`provider_name`、`soc`、`mutex_groups`、`invoke_modes`、`capability_manifest`、`contract_version`

---

### 3.4 GET `/v1/providers/{provider_id}`

查询单个 Provider 记录。

---

### 3.5 POST `/v1/providers/{provider_id}/activate`

从 `fault` / `registering` 恢复为 `active`。

**权限**：`dev.provider.control`

---

### 3.6 POST `/v1/providers/{provider_id}/drain`

进入 `draining`：**拒绝新租约与新调用**，在途调用可继续（AC-P-04）。

---

### 3.7 POST `/v1/providers/{provider_id}/shutdown`

`draining → unloaded`，并释放该 Provider 下全部租约。

---

### 3.8 PUT `/v1/providers/{provider_id}/health`

Provider 健康上报。

**请求体**

```json
{ "health": "ready | degraded | unavailable", "detail": "..." }
```

`unavailable` 时阶段置 `fault`（对齐 E-PROV-1802 重路由语义）。

---

### 3.9 POST `/v1/leases`

申请租约（§4.5）。

**权限**：`dev.lease.acquire`

| 字段 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `capability_id` | string | — | 必填 |
| `provider_id` | string | — | 必填 |
| `skill_instance_id` | string | — | 必填 |
| `ttl_ms` | int | 2000 | 租约时长 |
| `exclusive` | bool | true | 独占 |
| `mutex_group` | string | Provider 首组 | 互斥组 |

**响应 201**：`lease_id`、`expires_at_mono_ns`、`provider_id`、`capability_id`

**错误**：`E-PROV-1805` 互斥占用；`E-PROV-1802` 非 Active / 不健康 / Draining

---

### 3.10 POST `/v1/leases/{lease_id}/renew`

**请求体**：`{ "ttl_ms": 2000 }`

---

### 3.11 DELETE `/v1/leases/{lease_id}`

释放租约（204）。

---

### 3.12 POST `/v1/providers/{provider_id}/invoke/sync`

在有效租约下执行 **同步 Mock 调用**（结构化输出占位，含 `stamp` 与 `confidence`）。

**请求体**

```json
{ "lease_id": "ls-1", "input": {} }
```

**错误**

| 码 | 场景 |
|---|---|
| `E-PROV-1801` | 租约无效或过期 |
| `E-PROV-1804` | 未声明 sync 模式 |
| `E-PROV-1807` | 标定过期（`require_calibration` + `calibration_valid=false`） |

---

## 4. Body Manifest（§4.6）

### 4.1 GET `/v1/bodies`

### 4.2 GET `/v1/bodies/{body_id}`

### 4.3 PUT `/v1/bodies`

上传或覆盖 Body Manifest；同时向 HAL 注册 `sensors` / `actuators` 设备。

权限：读 `app.provider.read`；写 `dev.provider.register`。

样例：`data/body_manifests/wheely-compact-02.json`

---

## 5. Unified HAL 接口（§4.8）

### 5.1 GET `/v1/hal/devices`

**Query**：`body_id`（可选）

**权限**：`app.hal.read`

### 5.2 GET `/v1/hal/devices/{device_id}`

### 5.3 POST `/v1/hal/devices/{device_id}/channels/{channel_id}/read`

**权限**：`dev.hal.access`

### 5.4 POST `/v1/hal/devices/{device_id}/channels/{channel_id}/write`

**请求体**：`{ "value": <任意 JSON> }`

**HAL 错误域**

| 码 | HTTP | 含义 |
|---|---|---|
| `E-HAL-3501` | 404 | 设备不存在 |
| `E-HAL-3502` | 503 | 驱动错误 |
| `E-HAL-3503` | 400 | 通道无效 |

---

## 6. Provider 错误码（§4.9）

| 码 | HTTP | retryable | 含义 |
|---|---|---|---|
| `E-PROV-1801` | 409 | 是 | 租约失效 |
| `E-PROV-1802` | 503 | 是 | 健康/阶段不可用 |
| `E-PROV-1803` | 500 | 是 | 内部异常 |
| `E-PROV-1804` | 501 | 否 | 调用模式未实现 |
| `E-PROV-1805` | 409 | 是 | 互斥占用 |
| `E-PROV-1806` | 400 | 否 | 注册校验失败 |
| `E-PROV-1807` | 412 | 否 | 标定过期 |
| `E-PROV-1808` | 400 | 否 | 环境不匹配 |

---

## 7. C++ 进程内契约（§4.2）

实现位于 `cxx/include/htwos/provider/`：`IProvider` 语义由 `ProviderManager` + 插件加载（后续）承载；当前 HTTP 层为管理面与集成测试等价暴露。