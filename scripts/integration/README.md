# 联调脚本说明

**推荐入口（仓库根）：** `htwos.ps1` / `htwos.cmd`（一键 `run` · `build` · `start` · `stop` · `status`）

| 脚本 | 作用 |
| --- | --- |
| `build_stack.ps1` | 按 `plugins.manifest.json` 的 `cmake_project` 独立构建；`-Plugins` 仅构建子图 |
| `start_stack.ps1` | manifest + `deployment/htwos.modules.conf` + CLI，P09 优先、拓扑 `load` |
| `stop_stack.ps1` | 读取 `deployment/runtime/stack.pids.json` 终止进程 |
| `run_integration_tests.ps1` | 执行 `tests/integration/ros_v1_stack_test.py` |

**默认 autoload（类 FreeSWITCH `modules.conf`）：** `deployment/htwos.modules.conf`  
**插件元数据：** `deployment/plugins.manifest.json`

```powershell
.\htwos.ps1 run
.\htwos.ps1 start -SkipBuild -Only gateway -DryRun
.\htwos.ps1 start -NoLoad intelligence,provider
```

覆盖单个二进制：`$env:HTWOS_EXE_PLATFORM = "D:\path\platform_service_cpp.exe"`

禁用插件：manifest `"enabled": false` 或 modules.conf `noload <plugin_id>`。

**Linux（开发机 + RK3588）：** [`build_linux.sh`](build_linux.sh) / `./htwos.sh build`（见 [`BUILD_AND_TEST.md`](../../docs/development/BUILD_AND_TEST.md) §0）。

**云端端到端（Linux）：**

```bash
cp deployment/env/active.env.example deployment/env/active.env   # 可选：实验室 LLM
./htwos.sh start --build
./htwos.sh cloud-console    # 新终端，浏览器 http://127.0.0.1:8200/
./htwos.sh test-e2e-cloud   # 或 UI 左侧「提交任务」
```

**Linux RCU 底层：** `build_stack.sh`（由 `build_linux.sh --target rk3588` 调用，见 [`BUILD_ARM_RCU.md`](../../docs/development/BUILD_ARM_RCU.md)）。