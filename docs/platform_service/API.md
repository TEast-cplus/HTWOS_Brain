# robot-platform（P09）接口文档

**实现：** `services/platform_service_cpp`  
**默认端口：** `8090`

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/v1/health` | `process_id=P09` |
| GET | `/v1/processes` | 读取 `HTWOS_PROCESSES_DIR` 下 Manifest |
| GET | `/v1/processes/{id}` | 单进程 Manifest |
| GET | `/v1/processes/health/all` | 探测各 Manifest `health_check.url` |
| GET | `/v1/metrics/system` | 资源指标占位（PERF-001） |