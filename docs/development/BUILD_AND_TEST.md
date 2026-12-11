# HTWOS_Brain 编译与测试指南

本文说明在 **Windows（PowerShell）** 下如何编译、运行单测与全栈联调集成测试。规范依据 **HTW-ROS-STD-001**；可拔插规则见 [`PLUGGABLE_DEVELOPMENT.md`](../standards/PLUGGABLE_DEVELOPMENT.md)。

**RK3588 / RDK S100 / RDK S600（Linux aarch64 RCU）** 请阅专用指南：[`BUILD_ARM_RCU.md`](BUILD_ARM_RCU.md)。

---

## 0. Linux 本机与 RK3588 统一编译

入口脚本：[`scripts/integration/build_linux.sh`](../../scripts/integration/build_linux.sh)（或仓库根 `./htwos.sh build`）。

| 运行环境 | 默认行为 | 产物目录 |
| --- | --- | --- |
| **x86_64 开发机** | `--target auto` → **native** | `services/*/build/` |
| **RK3588 板端** | `--target auto` → **rk3588** 本机 | `services/*/build-rk3588/` |
| **x86_64 打 RK3588 包** | `--target rk3588`（自动 `--cross`） | `services/*/build-rk3588/` |

```bash
chmod +x htwos.sh scripts/integration/build_linux.sh
./htwos.sh build                          # 按机器自动选择
./htwos.sh build-native --plugins task    # 仅 Task（开发机）
./htwos.sh build-rk3588 --stage /opt/htwos/bin
```

**一键启停（全栈 manifest 拓扑）**：

```bash
./htwos.sh build-native                        # 若尚未编译
./htwos.sh start                               # 默认不编译，按 depends_on 顺序拉起
./htwos.sh start --build                       # 启动前先全栈编译
./htwos.sh start --dry-run                     # 仅查看将执行的命令
./htwos.sh stop                                # 依据 deployment/runtime/stack.pids.json 结束进程
```

日志目录：`deployment/runtime/logs/<plugin_id>.log`。板端或交叉产物：`./htwos.sh start --rcu rk3588`。

**时序图 01（任务接入 + System 2 规划）**：全栈启动后执行 `./htwos.sh test-seq01`（或 `scripts/integration/smoke_seq01.sh`）。步骤与 Gateway 入口说明见 [`docs/integration/SEQ01_GATEWAY_FLOW.md`](../integration/SEQ01_GATEWAY_FLOW.md)。P02 API 见 [`docs/intelligence_service/API.md`](../intelligence_service/API.md)。

对齐项（HTTP MVP）：**M0** `event_bus` **8098** · **CM** `context` **8096** · **MM** `memory` **8094** · **P05** 意图模型 `intent.understand.v1`（`IntentInferencer`）。manifest 已为 `task` / `intelligence` 注入对应 `HTWOS_*_URL`。

**时序图 02（Skill / Capability / Provider 可观测）**：`./htwos.sh test-seq02`。链路事件 `skill.*` / `capability.*` / `provider.*` 写入 M0；查询 `GET /v1/execution-chain?trace_id=`、`GET /v1/invocations?trace_id=`。P04 在配置 `HTWOS_PROVIDER_URL` 时租约并调用 Provider（失败则降级 mock）。

环境变量：`HTWOS_BUILD_TARGET`、`HTWOS_RCU`、`HTWOS_CMAKE_EXTRA`（如 `-DTASK_SERVICE_BUILD_TESTS=OFF`）。

---

## 1. 环境准备

| 组件 | 要求 | 说明 |
| --- | --- | --- |
| **CMake** | ≥ 3.20 | `cmake --version` |
| **C++ 编译器** | C++20 | 推荐 **Visual Studio 2022**（「使用 C++ 的桌面开发」）或 **Build Tools for Visual Studio** |
| **Python** | 3.8+ | 集成测试 `tests/integration/ros_v1_stack_test.py`、Python 服务 pytest |
| **Git** | 可选 | `-DHTWOS_PREFER_VENDOR_DEPS=OFF` 时需 Git 拉取 FetchContent |
| **网络** | 可选 | 默认离线：[`HtwosFetchDeps.cmake`](../interfaces/cpp/cmake/HtwosFetchDeps.cmake) 使用 `capability_service_cpp/vendor` 的 json/httplib；单元测试需 googletest 时可设 `HTWOS_GITHUB_MIRROR` 或联网 |

建议在 **「x64 Native Tools Command Prompt for VS」** 或已加载 MSVC 环境的 PowerShell 中执行编译。

```powershell
# 使用 Visual Studio 生成器示例（在仓库根或各服务目录）
cmake -G "Visual Studio 17 2022" -A x64 -S . -B build
cmake --build build --config Release
```

仅安装 Clang、未安装 MSVC 标准库时，可能出现无法找到 `<string>` 等头文件——请改用 VS 工具链。

---

## 2. 编译方式概览

| 方式 | 适用场景 | 入口 |
| --- | --- | --- |
| **A. 联调全栈** | P01–P09 + Task + Skill + Provider，与 `plugins.manifest.json` 一致 | `scripts/integration/build_stack.ps1` |
| **B. 根 Superbuild** | 快速编译部分新服务（**不含** Skill / Provider） | 仓库根 `CMakeLists.txt` |
| **C. 单服务** | 开发单个模块 | 各 `services/*/CMakeLists.txt` |

默认产物路径（Release）：

- `services\<name>\build\Release\<target>.exe`
- 部分配置下为 `services\<name>\build\<target>.exe`

联调脚本会在 `executable_candidates` 中依次尝试上述路径。

---

## 3. 方式 A：联调全栈构建（推荐）

**一键（编译 + 按 autoload 启动）：**

```powershell
cd e:\HTWOS_brain
.\htwos.ps1 run
```

仅构建（目录来自 `plugins.manifest.json` → `cmake_project`，共 **11** 个 CMake 工程）：

```powershell
.\scripts\integration\build_stack.ps1
# 或
.\htwos.ps1 build
```

Debug 构建：

```powershell
.\scripts\integration\build_stack.ps1 -Config Debug
```

包含目录（节选）：

| 相对路径 | 可执行目标（示例） |
| --- | --- |
| `services\platform_service_cpp` | `platform_service_cpp` |
| `services\task_service_cpp` | `task_service_cpp` |
| `services\capability_service_cpp` | `capability_service_cpp` |
| `services\gateway_service_cpp` | `gateway_service_cpp` |
| `services\skill_service\cxx` | `skill_service` |
| `services\provider_service\cxx` | `provider_service` |
| … | 见 [`plugins.manifest.json`](../../deployment/plugins.manifest.json) |

---

## 4. 方式 B：仓库根 Superbuild

```powershell
cd e:\HTWOS_brain
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

**注意：** 根 [`CMakeLists.txt`](../../CMakeLists.txt) 当前 **未** `add_subdirectory` `skill_service/cxx` 与 `provider_service/cxx`。九进程全栈请使用 **方式 A**，不要仅依赖根目录 `build`。

---

## 5. 方式 C：单服务构建与 ctest

通用步骤：

```powershell
cd e:\HTWOS_brain\services\<服务目录>
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### 5.1 常用服务

| 服务 | 目录 | 测试框架 | 额外说明 |
| --- | --- | --- | --- |
| Capability（契约主实现） | `capability_service_cpp` | doctest | 可用 `.\scripts\build_and_test.ps1` |
| Task（C++ 权威） | `task_service_cpp` | GoogleTest | 运行：`task_service_cpp.exe 8089` |
| Gateway | `gateway_service_cpp` | GoogleTest | 默认端口 8080 |
| Platform | `platform_service_cpp` | GoogleTest | `--processes-dir` 指向仓库 `processes/` |
| Control | `control_service_cpp` | GoogleTest | P08，默认 8095 |
| Model | `model_runtime_cpp` | GoogleTest | 默认 8092 |
| Skill | `skill_service\cxx` | GoogleTest | 默认 8301 |
| Provider | `provider_service\cxx` | GoogleTest | 默认 8401 |

Capability 格式化（可选）：

```powershell
cd e:\HTWOS_brain\services\capability_service_cpp
.\scripts\format.ps1
```

### 5.2 直接运行测试可执行文件

```powershell
.\build\Release\capability_service_tests.exe
.\build\Release\task_service_tests.exe
```

---

## 6. Python 参考实现测试（可选）

与 C++ 契约并行存在的 MVP，用于快速回归与文档归档。

```powershell
# Task
cd e:\HTWOS_brain\services\task_service
pip install -r requirements.txt
pytest tests -v

# Capability（演示 ID，非 §3.5 十二项权威）
cd e:\HTWOS_brain\services\capability_service
pip install -r requirements.txt
pytest tests -q

# Skill（若存在 tests）
cd e:\HTWOS_brain\services\skill_service
pip install -r requirements.txt
pytest tests -q
```

范围与验收见：

- [`docs/task_service/TEST_SCOPE_AND_ACCEPTANCE.md`](../task_service/TEST_SCOPE_AND_ACCEPTANCE.md)
- [`docs/capability_service/TEST_SCOPE.md`](../capability_service/TEST_SCOPE.md)
- `services/skill_service/docs/TEST_SCOPE.md`

---

## 7. 全栈联调集成测试（IT-01～IT-10）

**前置：** 已完成 **方式 A** `build_stack.ps1`。

### 7.1 一键

```powershell
cd e:\HTWOS_brain
.\scripts\integration\run_integration_tests.ps1 -StartStack -StopAfter
```

等价于：构建（若未 `-SkipBuild`）→ `start_stack.ps1` → Python 集成套件 → `stop_stack.ps1`。

### 7.2 分步

```powershell
cd e:\HTWOS_brain

.\scripts\integration\build_stack.ps1          # 已构建可跳过
.\scripts\integration\start_stack.ps1         # P09 优先，拓扑启动
.\scripts\integration\run_integration_tests.ps1 -NoStack
.\scripts\integration\stop_stack.ps1
```

仅查看启动计划、不拉进程：

```powershell
.\scripts\integration\start_stack.ps1 -DryRun
```

已构建、跳过 rebuild：

```powershell
.\scripts\integration\start_stack.ps1 -SkipBuild
```

### 7.3 产物与文档

| 路径 | 内容 |
| --- | --- |
| `deployment/runtime/stack.pids.json` | 本次栈进程 PID |
| `deployment/runtime/integration_report.json` | IT 通过/失败/跳过汇总 |
| [`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md) | 用例矩阵与 AC-INT-* |
| [`scripts/integration/README.md`](../../scripts/integration/README.md) | 脚本说明 |

### 7.4 手工冒烟

```powershell
Invoke-RestMethod http://127.0.0.1:8090/v1/health
Invoke-RestMethod http://127.0.0.1:8080/v1/health
Invoke-RestMethod http://127.0.0.1:8090/v1/processes/health/all
```

端口表：[`deployment/ros_v1_ports.json`](../../deployment/ros_v1_ports.json)。

---

## 8. 可拔插配置

| 操作 | 方法 |
| --- | --- |
| 默认 autoload | `deployment/htwos.modules.conf`（`load` / `noload`，`load_policy=merge\|manifest\|conf`） |
| 命令行动态加载 | `.\htwos.ps1 start -Only gateway` · `-Load intelligence` · `-NoLoad provider` |
| 禁用插件 | manifest `"enabled": false` 或 modules.conf `noload <plugin_id>` |
| 覆盖二进制 | `$env:HTWOS_EXE_PLATFORM = "完整路径\platform_service_cpp.exe"`（其他见各插件 `executable_env`） |
| 指定仓库根 | `$env:HTWOS_BRAIN_ROOT = "e:\HTWOS_brain"` |
| Gateway → Task | 默认 `TASK_SERVICE_BASE_URL=http://127.0.0.1:8089`（gateway 插件 `env`） |

`optional: true` 的插件（data、communication、intelligence、provider）缺失二进制时可跳过启动；集成用例 IT-09 等对 optional 失败记 **SKIP** 且不令进程 exit 1。

---

## 9. 单进程运行示例

工作目录建议为仓库根 `e:\HTWOS_brain`，以便相对路径与 Manifest 一致。

```powershell
cd e:\HTWOS_brain

# P09 Platform
.\services\platform_service_cpp\build\Release\platform_service_cpp.exe `
  --port 8090 --processes-dir e:\HTWOS_brain\processes

# P04 Capability
$env:CAPABILITY_HTTP_PORT = "8077"
.\services\capability_service_cpp\build\Release\capability_service_cpp.exe

# Task（Gateway 上游）
.\services\task_service_cpp\build\Release\task_service_cpp.exe 8089

# P01 Gateway（需 Task 已监听 8089）
$env:TASK_SERVICE_BASE_URL = "http://127.0.0.1:8089"
.\services\gateway_service_cpp\build\Release\gateway_service_cpp.exe --port 8080
```

---

## 10. 推荐日常流程

```powershell
cd e:\HTWOS_brain
.\scripts\integration\build_stack.ps1
.\scripts\integration\run_integration_tests.ps1 -StartStack -StopAfter
```

通过后更新 [`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md) 第四节「执行记录」，并视需要更新 [`docs/test/V1_ACCEPTANCE_MATRIX.md`](../test/V1_ACCEPTANCE_MATRIX.md)。

---

## 11. 故障排查

| 现象 | 建议 |
| --- | --- |
| 标准库头文件找不到 | 安装 VS C++ 工作负载，使用 Developer PowerShell |
| `cmake` 未找到 | 安装 CMake 并加入 PATH |
| FetchContent / Git 失败 | 检查网络与 Git；Capability 可依赖本地 `vendor/` |
| `executable not found` | 执行 `build_stack.ps1` 或设置 `HTWOS_EXE_*` |
| Health 检查超时 | 查端口占用；增大 `plugins.manifest.json` → `startup.health_wait_sec` |
| 根 `ctest` 不全 | Skill/Provider 仅在各服务 `build` 或 `build_stack` 中 |
| IT-05 失败 | 确认 `task_service_cpp`（8089）与 `gateway_service_cpp`（8080）均已健康 |

---

## 12. 相关链接

- 仓库总览：[`README.md`](../../README.md)
- 验收矩阵：[`docs/test/V1_ACCEPTANCE_MATRIX.md`](../test/V1_ACCEPTANCE_MATRIX.md)
- 实施索引：[`docs/standards/V1_IMPLEMENTATION_INDEX.md`](../standards/V1_IMPLEMENTATION_INDEX.md)
- 联调变更：[`docs/integration/CHANGELOG.md`](../integration/CHANGELOG.md)