# robot-gateway 版本履历

## [1.0.6] - 2026-12-11

### 修复

- **GET Task 代理**：恢复默认经 **curl 子进程**转发（含 `GET /v1/tasks`、带 query 列表与详情）；同线程 socket 在 httplib worker 下会导致 **进程无声退出**，表现为云端控制台拉取任务列表后 Gateway 不在线（`gateway.log` 仅有入站、无出站即重启横幅）。
- `forwardToTaskViaCurl`：GET 不再创建空临时 body 文件；POST 仍写临时文件。
- 调试：设 `HTWOS_GATEWAY_GET_INPROCESS=1` 可强制 GET 走进程内 socket（不推荐生产）。

## [1.0.5] - 2026-12-09

### 修复

- Task 代理：**GET**（含 `/v1/tasks/{id}/status`）默认改由 **curl 子进程**转发，避免同线程 socket 导致网关进程退出、`curl (52) Empty reply`。

### 变更

- `POST /v1/tasks`：代理前后打印 **`转发创建任务` / `创建任务代理完成`**，含 `goal`（请求体 `input.content`）与上游 `task_id`。

## [1.0.4] - 2026-12-09

### 修复

- `POST /v1/tasks`：请求体写入临时文件后经 socket **流式**转发 Task，避免 httplib 在同线程聚合 `request.body` 后代理阶段 `std::bad_alloc`（`task.log` 无入站记录时可据此判定为 P01 而非 Task）。

## [1.0.3] - 2026-12-09

### 修复

- Task 反向代理默认 **进程内 socket**（`forwardToTaskInProcess`），避免在 httplib 多线程环境下 `fork`+curl 导致父进程 `std::bad_alloc`（冒烟 `POST /v1/tasks` 空体 / `Expecting value`）。
- 可选 `HTWOS_GATEWAY_PROXY_CURL=1` 时用 `posix_spawn` 调系统 `curl` 转发（仍依赖本机 `curl`）。
- `POST /v1/tasks` 改回 httplib **常规读体**（`request.body`），不再使用 `ContentReader` 回调聚合 body。
- 进程版本字符串 `1.0.3-cpp`；启动日志含 `task_proxy=socket`。`start_stack`/`stop_stack` 启动前释放 manifest 端口，避免旧 gateway 占 8080 导致新二进制未生效。

## [1.0.2] - 2026-12-09

### 修复

- Task 反向代理：改用 **socket 同步转发**（`task_proxy_client`），避免同进程 `httplib::Client` 与 `Server` 组合异常；`POST` 经 `ContentReader` 读体。
- Task 反向代理：用 `set_content` 回写上游响应；代理 `GET /v1/tasks/*/status`。

### 文档

- 任务创建端到端验收：`POST /v1/tasks` → Task → P02 StartAgent，见 [`docs/integration/SEQ01_GATEWAY_FLOW.md`](../integration/SEQ01_GATEWAY_FLOW.md)。

## [1.0.1] - 2026-12-07

### 变更

- Task `POST` 代理读超时默认 **120s**（`GATEWAY_TASK_PROXY_READ_TIMEOUT_SEC`），支撑同步 E2E 编排。
- 联调 **IT-14**（Gateway 全链：规划→Skill→Capability→Control→`SUCCEEDED`）。

## [1.0.0] - 2026-12-07

### 新增

- P01 `gateway_service_cpp`：Task API 反向代理、`GET /v1/health`（`process_id=P01`）。
- 环境变量 `TASK_SERVICE_BASE_URL`、`GATEWAY_HTTP_PORT`；插件 ID `gateway`（[`plugins.manifest.json`](../../deployment/plugins.manifest.json)）。
- 联调用例 **IT-04、IT-05**（[`docs/integration/TEST_SCOPE.md`](../integration/TEST_SCOPE.md)）。