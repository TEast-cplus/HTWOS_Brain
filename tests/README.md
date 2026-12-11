# Robot OS 测试分层（§17）

| 目录 | 用途 |
| --- | --- |
| `unit/` | 各服务 `services/*/tests`（当前主路径） |
| `contract/` | 跨契约一致性（待接入 `interfaces/proto` 生成物） |
| `integration/` | 多进程联调（Gateway + Task + Platform） |
| `safety/` | 急停/限幅场景 |
| `performance/` | 板端 PERF 基线 |

验收矩阵：[`docs/test/V1_ACCEPTANCE_MATRIX.md`](../docs/test/V1_ACCEPTANCE_MATRIX.md)。