# HTWOS 链路日志规范

| 版本 | 1.0.0 |
| --- | --- |

## 1. 行格式（固定）

```text
[YYYY-MM-DD HH:MM:SS.mmm] | 级别 | 服务 | 类别 | 阶段 | 中文摘要 | key=value ...
```

| 字段 | 说明 |
| --- | --- |
| 时间 | 本地时区，**毫秒** 三位 |
| 级别 | `DEBUG` / `INFO` / `WARN` / `ERROR` |
| 服务 | 中文简称，如 `P01网关`、`SVC-任务`、`P03技能` |
| **类别** | **`HTTP请求`** 入站 · **`HTTP响应`** 出站 · **`内部`** 进程内状态机/编排 |
| 阶段 | `入口` `规划` `调度` `技能` `能力` `安全` `出口` `失败` |
| 中文摘要 | HTTP 为 `入站`/`出站`；内部为业务短句 |
| 键值对 | `trace_id`、`task_id`、`robot_id`、`skill_name` 等 |

## 2. 实现

- 头文件：[`interfaces/cpp/include/htwos/common/trace_log.hpp`](../../interfaces/cpp/include/htwos/common/trace_log.hpp)
- API：`htwos::common::traceLog(level, service_cn, phase, message_cn, fields)`
- 辅助：`makeLogField(key, value)`、`logDisplayValue`、`logCStringView`（可空 C 字符串）

### 2.1 空参与防异常

| 场景 | 行为 |
| --- | --- |
| `service_cn` / `message_cn` 为空 | 输出 `-`，**不抛异常** |
| 字段值为空 | 输出 `key=-` |
| 字段名为空 | **跳过**该字段 |
| `fields` 默认 `{}` | 合法，仅输出固定五段 |
| 日志级别低于 `HTWOS_LOG_LEVEL` | 直接返回，不写 stderr |
| 多线程并发 | `mutex` 保证单行原子输出 |

注意：请勿用 **nullptr** 构造 `std::string_view` 再传入 `traceLog`（C++ 未定义行为）；应使用 `logCStringView(ptr)` 或 `std::string`。

### 2.2 中文不乱码（Windows / Linux）

| 平台 | 行为 |
| --- | --- |
| **Windows 控制台** | 首次写日志时对交互式 stderr 调用 `SetConsoleOutputCP(CP_UTF8)`，并以 **UTF-8 原始字节** 写入 stderr（不经 `iostream` 代码页转码） |
| **Linux / WSL** | 尝试 `setlocale(LC_CTYPE, "C.UTF-8")`；终端默认 UTF-8 时中文正常 |
| **重定向到文件** | 始终写入 UTF-8 文本；用 UTF-8 编辑器查看 |

编译：MSVC 工程请在 `CMakeLists` 中 `include` [`HtwosUtf8.cmake`](../../interfaces/cpp/cmake/HtwosUtf8.cmake) 并调用 `htwos_enable_utf8_source_global()`（超级工程根 `CMakeLists.txt` 已统一开启）。

## 3. 环境变量

| 变量 | 默认 | 说明 |
| --- | --- | --- |
| `HTWOS_LOG_LEVEL` | `INFO` | 过滤阈值：`DEBUG` 最细 |
| `HTWOS_LOG_DIR` | `{仓库}/logs` | 日志根目录（与 `services/` 同级） |
| `HTWOS_BRAIN_ROOT` | 自动探测 | 指定仓库根时日志为 `{根}/logs/` |
| `HTWOS_LOG_MAX_MB` | `500` | 单日志文件上限 |
| `HTWOS_LOG_RETENTION_DAYS` | `30` | 按服务子目录清理过期 `.log` |

文件落盘：`logs/{服务名}/YYYYMMDD-HH-{服务名}.log`，实现见 [`trace_file_sink.hpp`](../../interfaces/cpp/include/htwos/common/trace_file_sink.hpp)。进程入口调用 `initServiceFileLogging("task_service_cpp")` 等。

## 3.0 文件目录说明

见仓库 [`logs/README.md`](../../logs/README.md)。

## 3.1 HTTP 访问日志

头文件：[`http_access_log.hpp`](../../interfaces/cpp/include/htwos/common/http_access_log.hpp)  
在 `registerRoutes` 末尾调用 `attachHttpAccessLogger(server, "服务名")`。

**每个 HTTP 调用两行**（同一 `log_seq` 关联）：

| 类别 | 阶段 | 摘要 | 典型字段 |
| --- | --- | --- | --- |
| HTTP请求 | 入口 | 入站 | `log_seq` `client_ip` `method` `path` `query` `body`… |
| HTTP响应 | 出口 | 出站 | 同上 + `status` `resp_len` |

**内部**日志（调度、规划、执行成功/失败等）类别为 `内部`，不重复 HTTP 字段；建议键顺序：`trace_id` → `task_id` → `robot_id` → 其它。

示例（一次 POST 创建任务）：

```text
[...] | INFO | SVC-任务 | HTTP请求 | 入口 | 入站 | log_seq=log-3 client_ip=127.0.0.1 method=POST path=/v1/tasks ...
[...] | INFO | SVC-任务 | 内部     | 调度 | 任务进入运行并准备执行链 | trace_id=... task_id=...
[...] | INFO | SVC-任务 | 内部     | 出口 | 任务执行成功 | trace_id=... task_id=...
[...] | INFO | SVC-任务 | HTTP响应 | 出口 | 出站 | log_seq=log-3 status=201 resp_len=120 ...
```

## 4. 主链路透传字段（建议）

`trace_id` → `task_id` → `skill`/`instance_id` → `capability_id` → `allowed` / `error_code`

## 5. 已埋点服务（C++ 联调栈）

| 服务 | 典型日志 |
| --- | --- |
| P01 Gateway | 代理创建/查询任务 |
| SVC-Task | 提交、自动规划、执行链、成功/失败 |
| P02 Intelligence | 规划请求与 steps 数量 |
| P03 Skill | 实例创建、Capability 调用、终态 |
| P08 Control | adapt/validate 结果 |