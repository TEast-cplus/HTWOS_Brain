# model-runtime 版本履历

## [1.1.1] - 2026-12-10

### 新增

- 仓库 [`config/rk3588.yaml`](../../config/rk3588.yaml) / [`config/rdk_s100.yaml`](../../config/rdk_s100.yaml)；`PlatformConfig` 解析；HTTP 推理仅用 `model_name`（不传 `path`）。见 [`config/README.md`](../../config/README.md)。

## [1.1.0] - 2026-12-10

### 新增

- **管理面 / 执行面分离**：`ModelRegistry` + `InferenceRuntime` + `ModelManager`。
- **AI Router** + **Inference Scheduler**（`HTWOS_MODEL_MAX_CONCURRENT`）；**RKLLM / OE-LLM Native Provider** 桩（无上层 SDK）。
- **统一推理** `POST /v1/infer`（Agent / Task Planner / Skill）；**Action Output Guard**（动作候选须经 Task/Skill/Safety 校验）。
- 文档 [`ARCHITECTURE.md`](ARCHITECTURE.md)。

## [1.0.1] - 2026-12-09

### 新增

- **`intent.understand.v1`**：`IntentInferencer` + `data/models/intent.understand.v1.weights.json`（`engine=intent_v1`、`tag_scores`）。
- P02 `ModelClient` 消费 `output.intent_tags`（不再本地关键词覆盖）。

## [1.0.0] - 2026-12-07

### 新增

- P05 注册/加载/推理 MVP；种子 `yolo.detect.v1`；`model_hash` 加载门禁（MODEL-012 子集）。
- 单元测试 `model_runtime_tests`；集成 **IT-07**。