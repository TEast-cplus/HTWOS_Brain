# robot-platform 版本履历

## [1.0.0] - 2026-12-07

### 新增

- P09 进程：`ProcessRegistry` 加载 `processes/*.json`、健康聚合、系统指标占位。
- 联调栈**最先启动**插件（`depends_on: []`）；用例 **IT-01～IT-03**。
- 单元测试 `platform_service_tests`：`ProcessRegistry.loadsJsonManifests`。