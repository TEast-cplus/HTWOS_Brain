# Model Runtime 双仓边界与意图 LLM 数据流

## 仓库与进程边界

| 层 | HTWOS_brain | HTWOS (`modules/model_runtime`) |
|----|-------------|----------------------------------|
| 角色 | **P05 可部署进程** `model_runtime_cpp`：Registry + Runtime + HTTP `/v1/infer` | **可复用 C++ 库**：Provider 工厂、RKLLM/OE-LLM、HTTP Chat 客户端 |
| 上层依赖 | P02 `ModelClient` 只调 P05 HTTP；**禁止**直连厂商 SDK | 供整机/其他服务链接；与 brain P05 通过 CMake 可选 `add_subdirectory` 对齐 |
| 配置 | `config/rk3588.yaml`、`config/rdk_s100.yaml`、`config/rdk_s100.lab.yaml` | 同名 YAML 语义应对齐；实验室板端 LLM 由 brain 平台配置指向 |

设计原则（与 `设计思路.md` 一致）：**管理面（注册/清单）与执行面（加载/推理/调度）分离**；语言类意图推理经 P05 代理到板端 OpenAI 兼容 HTTP，请求只带 `model_name`，不带权重 `path`。

## RDK S100 实验室：Qwen3 意图 + 分步规划

板端已部署：`http://192.168.127.10:8080/v1`，模型名 `qwen3_0.6b_w8`。

```text
用户 goal → Gateway/P01 → P02 StartAgent
  → P02 ModelClient POST /v1/models/intent.llm.v1/infer
  → P05 IntentInferencer（system prompt + user）
  → HTTP POST .../v1/chat/completions
  → 解析 JSON（primary_intent, plan_steps, target, location）
  → P02 generateTaskGraph：优先消费 plan_steps
  → TaskGraph → P03 执行 Skill 链
```

### 环境变量

**注意：** `HTWOS_MODEL_HTTP_INFER` / `HTWOS_PLATFORM_CONFIG` 必须在 **P05 进程**里生效（`./htwos.sh start` 之前 export，或写入 `deployment/env/active.env`）。仅在执行 curl 的 shell 里设置不会打开 HTTP 推理。

```bash
cp deployment/env/active.env.example deployment/env/active.env
# 按需改板端 IP
./htwos.sh stop && ./htwos.sh start --build
```

或手动：

```bash
export HTWOS_BRAIN_ROOT=~/working/HTWOS_brain
export HTWOS_PLATFORM_CONFIG=$HTWOS_BRAIN_ROOT/config/rdk_s100.lab.yaml
export HTWOS_MODEL_HTTP_INFER=1
export HTWOS_INTENT_USE_LLM=1
export HTWOS_SOC=rdk_s100
./htwos.sh stop && ./htwos.sh start
```

可选：`HTWOS_INTENT_MODEL=intent.llm.v1` 显式指定契约模型 ID。

### 契约模型

- `intent.understand.v1`：规则关键词（离线/回退）。
- `intent.llm.v1`：经平台 HTTP 调 Qwen，输出含 `plan_steps`（`navigate_to` → `recognize_target` → `grasp_object` 等）。

System prompt：`data/models/intent_parser.system.prompt`。

### 验收 curl（仅 P05）

```bash
curl -sS -X POST http://127.0.0.1:8092/v1/models/intent.llm.v1/infer \
  -H 'Content-Type: application/json' \
  -d '{"input":{"prompt":"导航到厨房拿水杯","task":"intent_understanding"}}' | jq .
```

期望 `output.plan_steps` 为有序技能步骤；P02 规划器会补 `observe_scene`（若 LLM 未给出）。

### `plan_steps` 为 null 时排查

1. 看完整响应：`jq '{success, error, output}'`；`success: false` 多为模型未加载（新版本 infer 会自动 load）。
2. 若 `output.llm_fallback: true`，查看 `output.llm_skip_reason`：未给 P05 设 `HTWOS_MODEL_HTTP_INFER=1` 或未设 `HTWOS_PLATFORM_CONFIG`。
3. LLM 只返回 `intent/target/location` 而无 `plan_steps` 时，P05 会按字段**合成** `navigate_to → recognize_target → grasp_object`。
4. 日志：`deployment/runtime/logs/model.log` 搜 `P05-Intent-LLM` / `P05-HTTP-LLM`。