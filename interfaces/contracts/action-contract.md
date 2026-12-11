# Action Contract（§15.6 索引）

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `robot_id` | string | 目标机器人 |
| `coordinate_frame` | string | `base_link` / `odom` / `map` |
| `validity_duration_ms` | int | 有效期（>0） |
| `issued_at.monotonic_ns` | int64 | 单调时钟发令时刻（用于陈旧检测） |
| `issued_at.utc_ns` | int64 | 可选 UTC |
| `target_state` | object | 提案状态（如 `linear_velocity_mps`） |

**实现：** `services/control_service_cpp` — `POST /v1/actions/chunks/adapt|validate`  
**测试：** [`docs/control_service/TEST_SCOPE.md`](../../docs/control_service/TEST_SCOPE.md)、IT-06/15/16