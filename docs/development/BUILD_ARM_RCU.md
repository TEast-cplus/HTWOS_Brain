# Linux ARM（RCU）编译与部署

在 **RK3588、RDK S100、RDK S600** 等 RCU（aarch64 Linux）上构建并运行 HTWOS Brain 逻辑服务栈。与 Windows 开发机上的 `htwos.ps1` 对称，Linux 侧入口为 **`htwos.sh`**。

## 1. 前置依赖

| 组件 | 说明 |
| --- | --- |
| **OS** | aarch64 Linux（官方 RCU 镜像或 Debian/Ubuntu arm64） |
| **CMake** | ≥ 3.20 |
| **编译器** | GCC/Clang，**C++20** |
| **Python** | 3.8+（`manifest_util.py`） |
| **Git** | 各服务 FetchContent 拉取依赖 |
| **curl** | `start_stack.sh` 健康检查 |

交叉编译（可选，在 x86_64 Linux 上）：

```bash
sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
```

## 2. RCU 配置档案

[`deployment/rcu_profiles.json`](../../deployment/rcu_profiles.json) 定义三套 RCU：

| `HTWOS_RCU` | 硬件 | 构建目录后缀 |
| --- | --- | --- |
| `rk3588` | Rockchip RK3588 | `build-rk3588` |
| `rdks100` | D-Robotics RDK S100 | `build-rdks100` |
| `rdks600` | D-Robotics RDK S600 | `build-rdks600` |

产物示例：`services/gateway_service_cpp/build-rk3588/gateway_service_cpp`。

工具链文件：`cmake/toolchains/rcu-*.cmake`（本机）与 `linux-aarch64-gnu-cross.cmake`（交叉）。

## 3. 一键编译（推荐）

**统一入口**（开发机与 RCU 共用）：[`scripts/integration/build_linux.sh`](../../scripts/integration/build_linux.sh)  
在板端 `auto` 即 RCU 本机构建；在 x86_64 上使用 `./htwos.sh build-rk3588` 将自动交叉编译。

在 **RCU 本机** SSH 登录后：

```bash
cd /path/to/HTWOS_brain
chmod +x htwos.sh scripts/integration/*.sh
./htwos.sh build-rk3588
```

其它板型：

```bash
./htwos.sh build-rdks100
./htwos.sh build-rdks600
```

等价于：

```bash
./htwos.sh build --target rk3588
# 或底层: ./scripts/integration/build_stack.sh --rcu rk3588
```

编译并收集二进制到部署目录（便于打包）：

```bash
./htwos.sh build-rk3588 --stage /opt/htwos/bin
```

## 4. 交叉编译（开发机 → RCU）

```bash
export HTWOS_CROSS=1
export HTWOS_SYSROOT=/path/to/rcu-sysroot   # 建议使用厂商 SDK / rootfs
./htwos.sh build --rcu rdks100 --cross --sysroot "$HTWOS_SYSROOT"
```

将 `--stage` 目录下的可执行文件拷贝到 RCU，并设置 `HTWOS_EXE_<PLUGIN>` 或保持与 `build-<rcu>` 相同相对路径。

## 5. 编译并启动

```bash
./htwos.sh run --rcu rk3588
./htwos.sh start --skip-build --dry-run   # 查看启动计划
./htwos.sh stop
```

启动顺序与依赖来自 [`deployment/plugins.manifest.json`](../../deployment/plugins.manifest.json)；默认 autoload 配置见 `deployment/htwos.modules.conf`（Linux `start_stack.sh` 当前以 manifest `enabled` 为准，与 Windows 完整 conf merge 将逐步对齐）。

## 6. 环境变量

| 变量 | 含义 |
| --- | --- |
| `HTWOS_BRAIN_ROOT` | 仓库根目录 |
| `HTWOS_RCU` | `rk3588` / `rdks100` / `rdks600` |
| `HTWOS_CROSS` | `1` 启用交叉编译 |
| `HTWOS_SYSROOT` | 交叉编译 sysroot |
| `HTWOS_BUILD_CONFIG` | `Release`（默认）等 |
| `HTWOS_BUILD_JOBS` | 并行度，默认 `nproc` |
| `HTWOS_EXE_*` | 覆盖各插件二进制路径（与 Windows 相同） |

## 7. 与 Windows 脚本对照

| Windows | Linux RCU |
| --- | --- |
| `htwos.ps1 build` | `htwos.sh build --rcu <profile>` |
| `build_stack.ps1` | `build_stack.sh`（`build/` 目录） |
| `build_stack.sh` | `build-<rcu>/` 目录 |
| `htwos.ps1 run` | `htwos.sh run` |

## 8. 常见问题

| 现象 | 建议 |
| --- | --- |
| x86_64 上未加 `--cross` | 在 RCU 本机构建，或安装 `aarch64-linux-gnu-g++` 并 `--cross` |
| FetchContent 失败 | 检查 RCU 网络与 Git；Capability 可使用本地 `vendor/` |
| 找不到可执行文件 | 确认 `HTWOS_RCU` 与构建目录一致；或设置 `HTWOS_EXE_PLATFORM` 等 |
| 链接缺少 pthread/ssl | 在 sysroot 或板载镜像中安装对应 dev 包后重试 |

## 9. 相关文档

- [`BUILD_AND_TEST.md`](BUILD_AND_TEST.md) — Windows / 通用说明  
- [`PLUGGABLE_DEVELOPMENT.md`](../standards/PLUGGABLE_DEVELOPMENT.md) — 插件清单规则  
- [`deployment/rcu_profiles.json`](../../deployment/rcu_profiles.json)