# P05 Model：Registry（管理面）与 Runtime（执行面）

对齐 `docs/设计思路.md` System 2 / M6 与下列设计原则。

## 调用链

```text
Agent (P02) / Task Planner / Skill (P03)
        │  UnifiedInferRequest（caller + priority + input）
        ▼
POST /v1/infer  或  POST /v1/models/{id}/infer
        │
        ├─ Model Manager ──► Model Registry（元数据、注册、期望 load_state）
        │
        └─ Inference Runtime（执行面）
              ├─ Inference Scheduler（并发槽位、队列等待）
              ├─ AI Router（backend / SOC → Provider）
              ├─ HttpRkllmProvider（RK3588 · 本机 RKLLM OpenAI HTTP）
              ├─ HttpOellmProvider（RDK S100 · OE-LLM OpenAI HTTP）
              └─ 共享库：`HTWOS/modules/model_runtime`（v2 再增 Native SDK 实现）
              └─ Action Output Guard（动作参数不直驱，须 Task/Skill/Safety 校验）
```

## 原则落地

| 原则 | 实现 |
| --- | --- |
| Registry 属管理面 | `ModelRegistry` 仅 manifest / load_state；`POST /v1/models/register` |
| Runtime 属执行面 | `InferenceRuntime` 持有已加载实例与 Provider；`GET /v1/runtime/instances` |
| 已加载模型不因 Registry/云端不可用而停推 | `setRegistryReachable(false)` 后仍可 `infer`；`stats.management_reachable` |
| 上层不得依赖芯片 SDK | Manifest 禁止 `rkllm_handle` 等字段；仅 `backend` + 统一 JSON IO |
| System 0 不依赖 LLM | 安全注释写入 `ActionOutputGuard`；无 LLM→急停通路 |
| 动作参数须校验 | 含 `action_chunk` / `joint_commands` 等输出包装为 `candidates` + `validation_required` |

## 平台配置

仓库 [`config/rk3588.yaml`](../../config/rk3588.yaml)、[`config/rdk_s100.yaml`](../../config/rdk_s100.yaml)：

- **`model.path`**：板端 **本地制品**（RK3588 `.rkllm` / S100 目录）；Native 登记与运维使用。
- **`runtime.mode: http`**：推理走 `runtime.base_url`，请求体只用 **`runtime.model_name`**，**不会**把 `path` 发给 HTTP 服务；OE-LLM 须在服务启动时按 **model id/自有配置** 加载权重。

## 环境变量

| 变量 | 说明 |
| --- | --- |
| `HTWOS_PLATFORM_CONFIG` | 显式平台 YAML 路径 |
| `HTWOS_SOC` | `rk3588` / `rdk_s100` → 默认 `config/<soc>.yaml` |
| `HTWOS_MODEL_HTTP_INFER` | `1` 时尝试 HTTP LLM（失败回退 Native 桩） |
| `HTWOS_MODEL_MAX_CONCURRENT` | 覆盖 YAML `inference.concurrency` |

## 种子模型（main 启动注册）

- `intent.understand.v1` — P02 意图（规则权重文件）
- `vla.policy.v1` — RKLLM W8A8 桩
- `vlm.scene.v1` — RK3588 VLM 桩
- `vlm.scene.s100` — OE-LLM Official 桩