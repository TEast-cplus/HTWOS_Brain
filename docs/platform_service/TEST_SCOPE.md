# robot-platform 测试范围

| 服务版本 | 1.0.0-cpp |
| --- | --- |

| 用例 | 模块 | 预期 |
| --- | --- | --- |
| PLT-UT-01 | `test_registry` | 加载 ≥9 个 Manifest，含 P01 |
| PLT-IT-01 | 集成 | health P09 |
| PLT-IT-02 | 集成 | `/v1/processes` ≥9 |
| PLT-IT-03 | 集成 | health/all 含必检 process_id |

验收：PROC-004 健康检查可通过 Platform 聚合验证。