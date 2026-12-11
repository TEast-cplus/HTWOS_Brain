# robot-control 测试范围

| 服务版本 | 1.0.0-cpp |
| --- | --- |

| 用例 | 场景 | 预期 |
| --- | --- | --- |
| CTL-UT-01 | 超速 | `allowed=false`, `E-SAF-0003` |
| CTL-UT-02 | 急停态 | `allowed=false`, `E-SAF-0001` |
| CTL-UT-03 | 陈旧 Chunk（`issued_at`） | `E-SAF-0008` |
| CTL-UT-04 | `limited` 限速 | 超速 `E-SAF-0003` |
| CTL-UT-05 | `adapt` 补齐字段 | validate 通过 |
| CTL-IT-06 | 合法 Chunk | `allowed=true` |
| CTL-IT-15 | 联调陈旧拒绝 | IT-15 |
| CTL-IT-16 | 急停/恢复 | IT-16 |

验收：SAFE-002/003/008 子集自动化通过率 **100%**。