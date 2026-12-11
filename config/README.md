# 平台模型配置（RK3588 / RDK S100）

| 文件 | 平台 | Native 后端 | 说明 |
| --- | --- | --- | --- |
| [`rk3588.yaml`](rk3588.yaml) | RK3588 | RKLLM | `model.path` 指向 **本地 RKLLM 制品**（`.rkllm`） |
| [`rdk_s100.yaml`](rdk_s100.yaml) | RDK S100 | OE-LLM | `model.path` 为 **部署侧制品路径**；HTTP 推理不读取该字段 |

## 字段语义

- **`model.path`**：板端/宿主机上的模型文件路径，供 **Native 加载器或运维脚本** 使用；**不会**作为 HTTP 请求体字段发给推理服务。
- **`runtime.mode: http`**：P05 `InferenceRuntime` 通过 `runtime.base_url` 调用 OpenAI 兼容接口；请求中使用 **`runtime.model_name`**（或 `model.id`），由 **对端 OE-LLM/RKLLM HTTP 服务** 在启动时自行绑定权重（OE-LLM 常见为按模型 ID/独立配置加载，**不得假定** HTTP 进程会自动 `mmap` 本机 `path`）。
- **`inference.concurrency`**：与 P05 `HTWOS_MODEL_MAX_CONCURRENT` 对齐；未设置环境变量时，加载配置后可由 `PlatformConfig` 写入调度器默认值。

## 选用配置

```bash
export HTWOS_SOC=rk3588          # 或 rdk_s100
export HTWOS_BRAIN_ROOT=/path/to/HTWOS_brain
# 可选显式指定：
export HTWOS_PLATFORM_CONFIG=$HTWOS_BRAIN_ROOT/config/rk3588.yaml

# 尝试 HTTP 推理（失败则落回 Native 桩成功）
export HTWOS_MODEL_HTTP_INFER=1
```

P05 启动时调用 `PlatformConfig::loadActive()`；`ai_router` / `native_provider` 读取当前平台，不在业务 Manifest 中暴露厂商 SDK 字段。