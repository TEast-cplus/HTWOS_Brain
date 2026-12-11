# Hbox `htw_navigate` 接入 HTWOS

将 **`/home/htw/working/hbox_sdk`** 中的底盘能力接到 HTWOS 执行链：

```text
Task → Skill navigate_to → Capability (navigation.goto / localization.get_pose)
     → Provider (nav2_provider@…) → [Hbox 桥接进程] → HboxSdk DDS → 底盘
```

Skill 契约**无需改名**：`navigate_to` 仍调用冻结能力 `navigation.goto` + `localization.get_pose`；桥接层把二者映射为 `htw_navigate` 的 `navigate_to` / `get_pose`。

---

## 1. 板端：Hbox 桥接进程（推荐）

在**已跑 Hbox 业务 DDS** 的机器上（与 `HboxSdk` 同进程域），实现一个小 HTTP 服务：

| 项 | 值 |
|----|-----|
| 默认端口 | `8410` |
| 路径 | `POST /v1/invoke` |
| 请求体 | `{ "capability_id": "navigation.goto", "input": { "action": "navigate_to", "goal_pose": {...} } }` |
| 响应 | `{ "status": "SUCCEEDED", "output": { "arrived": true, "pose": {...} } }` |

桥接内部：

```cpp
#include "hbox_sdk/hbox_sdk.h"
#include "hbox_sdk/htw_navigate.h"

// 1. 创建 hros::Node，构造 HboxSdk + HtwNavigate(nav)
// 2. HTTP 收到 JSON input 后：nav.invoke(poco_in, poco_out)
// 3. 将 poco_out 转成 nlohmann::json 作为 output 返回
```

`HtwNavigate::invoke` 的 `action` 与 Hbox 命令见 [`hbox_sdk/README.md`](../../../hbox_sdk/README.md)。

桥接只需在机器人侧部署一次；HTWOS 栈可通过环境变量指向它。

---

## 2. HTWOS Provider：启用桥接

已实现 **`tryHboxBridgeInvoke`**（`services/provider_service/cxx/src/hbox_bridge.cpp`）。

在 **`./htwos.sh start` 之前** 导出：

```bash
export HTWOS_HBOX_BRIDGE_URL=http://127.0.0.1:8410
```

可写入 [`deployment/env/active.env`](../../deployment/env/active.env)（需 `stop` 后重新 `start` 以继承环境）。

行为：

- `localization.get_pose` → 桥接 `input.action=get_pose`
- `navigation.goto` → `input.action=navigate_to`，并转发 Skill 的 `goal_pose` / `map_id` / `location_hint`
- `htw_navigate`（若将来注册为独立能力）→ 原样转发 `input`

桥接失败或 URL 未设置时，回退为 Provider **stub**（`defaultCapabilityOutput`）。

确保 P04 能调到 Provider（默认已开）：

```bash
export HTWOS_PROVIDER_URL=http://127.0.0.1:8401
```

---

## 3. 能力注册（保持现状即可）

| 组件 | 配置 |
|------|------|
| Skill | `services/skill_service/data/manifests/navigate_to.json` |
| Capability 种子 | `navigation.goto`、`localization.get_pose`（`capability_service_cpp`） |
| Provider 种子 | `nav2_provider@rk3588-01` 已声明上述 capability |

无需新增 `htw_navigate` 能力 ID 即可跑通；若希望平台显式可见，可在 `seed_data.cpp` 增加一行 `htw_navigate` 并挂到同一 Provider。

---

## 4. 端到端验证

```bash
# 终端 A：Hbox 桥接（板端/本机）
# ./hbox_navigate_bridge --port 8410

# 终端 B：HTWOS
export HTWOS_HBOX_BRIDGE_URL=http://127.0.0.1:8410
./htwos.sh stop && ./htwos.sh start

# 直接测 Capability（可选）
curl -s -X POST http://127.0.0.1:8077/v1/capabilities/localization.get_pose/invoke \
  -H 'Content-Type: application/json' \
  -d '{"caller_id":"skill.executor","skill_instance_id":"sk-test","input":{}}'

curl -s -X POST http://127.0.0.1:8077/v1/capabilities/navigation.goto/invoke \
  -H 'Content-Type: application/json' \
  -d '{"caller_id":"skill.executor","skill_instance_id":"sk-test","input":{"goal_pose":{"x":1,"y":0,"theta":0},"map_id":"default"}}'

# 或走 Gateway 任务（会执行 navigate_to Skill）
./htwos.sh test-seq02
```

---

## 5. 参数对照

| Skill `navigate_to` input | `htw_navigate` / Hbox |
|-------------------------|------------------------|
| `goal_pose.x/y/theta` | `GOAL` 的 x/y/theta |
| `map_id` | `map_name` / `map` |
| `location_hint` / `target_location` | `location` → 先 `GET_TASK_POSE` 再 `GOAL` |
| `tolerance_m` | `tolerance` |

| `localization.get_pose` 输出 | 桥接 `get_pose` 的 `pose` + `frame_id` |

---

## 6. 常见问题

| 现象 | 处理 |
|------|------|
| Provider 仍返回 `x:0,y:0` stub | 检查 `HTWOS_HBOX_BRIDGE_URL` 是否被 `start_stack` 继承；`curl` 桥接 `/v1/invoke` |
| HboxSdk 未登录 | 桥接需等 `IsLogin()`；SDK 已发 `LOGIN`+`HEART` |
| 导航超时 | 调高 `GATEWAY_TASK_PROXY_READ_TIMEOUT_SEC` 与桥接 HTTP 读超时（导航可能 >60s） |

相关代码：`hbox_sdk` · `provider_service` `hbox_bridge.cpp` · Skill `navigate_to.json`。