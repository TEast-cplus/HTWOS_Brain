# Skill Service API 接口文档

| 属性 | 内容 |
|---|---|
| 服务标识 | `skill_service`（SVC-301～SVC-310 / Skill Runtime 管理面） |
| 契约依据 | 《Robot OS V1.0 核心契约设计规范》**第二章 Skill 契约 §2.6** |
| 协议 | HTTP/JSON（与 Task Service 一致，可扩展 gRPC） |
| 基础路径 | `/v1` |
| 鉴权 | 请求头 `X-Auth-Scope`：逗号分隔权限列表 |

## 1. 设计原则

- 普通应用优先使用 **Task API**；Skill API 面向行业应用、开发者与高级 Agent（§2.6）。
- 技能元数据在启动时由 **Skill Registry** 缓存到本地，执行期不依赖在线注册中心（AC-S-02）。
- 错误体遵循 `htwos::contract::ErrorCode`：`domain` + `code` + `retryable` + `detail`（§0.3、§0.6）。

## 2. 权限

| 权限 | 说明 |
|---|---|
| `app.skill.read` | 列出技能、查询 Manifest、查询实例 |
| `dev.skill.invoke` | `POST .../instances` 实例化技能 |
| `app.skill.control` | 取消技能实例 |

## 3. 接口清单

### 3.1 GET `/v1/skills`

列出可用技能（按本体与权限过滤）。

**Query**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `robot_id` | string | 否 | 与 Manifest `body_compatibility.body_ids` 交叉过滤 |

**权限**：`app.skill.read`

**响应 200**

```json
[
  {
    "skill_name": "grasp_object",
    "display_name": "抓取物体",
    "description": "...",
    "contract_version": "1.0.0",
    "permissions": ["manipulation.execute", "arm.lease"]
  }
]
```

---

### 3.2 GET `/v1/skills/{skill_name}`

查询完整 **Skill Manifest**（§2.2）。

**权限**：`app.skill.read`

**响应 200**：Manifest JSON（含 `input_schema`、`recovery`、`test_hooks` 等）。

**错误**

| HTTP | code | 场景 |
|---:|---|---|
| 404 | E-SKILL-0404 | 技能不存在 |
| 403 | E-SKILL-0403 | 权限不足 |

---

### 3.3 POST `/v1/skills/{skill_name}/instances`

直接实例化技能（高级开发者 / 行业应用）。

**权限**：`dev.skill.invoke`

**请求体**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `robot_id` | string | 是 | 目标机器人 |
| `trace_id` | string | 否 | 透传追踪；缺省时服务生成 |
| `input` | object | 是 | 须满足 Manifest `input_schema` |
| `strategy` | string | 否 | 指定 `execution.strategies[].name` |
| `test_mode` | boolean | 否 | 测试钩子（仅联调） |

**响应 202**

```json
{
  "instance_id": "sk-grasp_object-0001",
  "skill_name": "grasp_object",
  "state": "SCHEDULED",
  "robot_id": "robot-001",
  "trace_id": "trace-9f21c0",
  "strategy": null,
  "progress": 0.0,
  "created_at": { "monotonic_ns": 0, "utc_ns": 0, "quality": "Synced" },
  "updated_at": { "monotonic_ns": 0, "utc_ns": 0, "quality": "Synced" },
  "failure": null,
  "links": {
    "status": "/v1/skills/instances/sk-grasp_object-0001",
    "cancel": "/v1/skills/instances/sk-grasp_object-0001/cancel"
  },
  "postconditions_passed": null,
  "teardown_called": false
}
```

**实例 ID 规则**（§0.4）：`sk-{skill_name}-{seq}`，4 位序号。

**常见错误**

| HTTP | code | 含义 |
|---:|---|---|
| 400 | E-SKILL-0501 | 输入不符合 schema |
| 409 | E-SKILL-0502 | 前置条件不满足 |
| 503 | E-SKILL-0503 / 0504 | 能力或模型不可用 |
| 403 | E-SKILL-0510 | 安全拒绝 |

---

### 3.4 GET `/v1/skills/instances/{instance_id}`

查询技能实例状态（§2.4 十四态之一）。

**权限**：`app.skill.read`

**终态**：`SUCCEEDED` | `FAILED` | `CANCELED` | `REJECTED`

---

### 3.5 POST `/v1/skills/instances/{instance_id}/cancel`

取消实例；行为受 Manifest `cancellation.mode` 约束（如 `after_chunk`）。

**权限**：`app.skill.control`

---

### 3.6 GET `/v1/health`

健康检查与契约版本探针。

```json
{ "status": "ok", "service": "skill_service", "contract": "skill@1.0.0" }
```

## 4. 技能状态机（摘要）

| 状态 | 说明 |
|---|---|
| DISCOVERED → … → RUNNING | 正常执行链 |
| RECOVERING | 恢复阶梯 L1～L4 |
| CANCELING → CANCELED | 取消清理 |
| SUCCEEDED / FAILED / REJECTED | 终态 |

非法迁移返回 **E-SKILL-0420**。

## 5. 内置技能（MVP）

| skill_name | 说明 |
|---|---|
| `observe_scene` | 场景观察 |
| `navigate_to` | 导航到目标 |
| `grasp_object` | 抓取（含 VLA → traditional 回退） |

Manifest 路径：`data/manifests/*.json`。

## 6. 本地运行

**Python（开发联调）**

```bash
cd services/skill_service
pip install -r requirements.txt
uvicorn app.main:app --host 0.0.0.0 --port 8301
```

**C++（推荐部署形态）**

```powershell
cd services/skill_service/cxx
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
$env:HTWOS_SKILL_MANIFEST_DIR = "..\data\manifests"
.\build\Release\skill_service.exe --port 8301
```

详见 [`../cxx/README.md`](../cxx/README.md)。

示例：

```bash
curl -H "X-Auth-Scope: app.skill.read" http://127.0.0.1:8301/v1/skills
```