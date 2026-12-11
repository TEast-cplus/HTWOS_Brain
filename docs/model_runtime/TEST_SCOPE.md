# model-runtime 测试范围

| 服务版本 | 1.0.0-cpp |
| --- | --- |

| 用例 | 场景 | 预期 |
| --- | --- | --- |
| MDL-UT-01 | 无 hash 拒绝 load | `load` 返回 false |
| MDL-UT-02 | 有 hash 可 load | `load` 返回 true |
| MDL-IT-07 | 列表含 YOLO 种子 | `yolo.detect.v1` 存在 |

验收：MODEL-001/003/006 门面可测，推理返回 `stats.latency_ms`。