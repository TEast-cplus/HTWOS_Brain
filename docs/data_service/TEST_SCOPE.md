# robot-data 测试范围

| 服务版本 | 1.0.0-cpp |
| --- | --- |
| 插件 | `optional: true` |

| 用例 | 场景 | 预期 |
| --- | --- | --- |
| DATA-IT-09 | POST 事件 | 202/200 |
| DATA-IT-01 | health | `process_id=P07`（待补 HTTP 单测） |

验收：DATA-001/002 子集；不参与 P0 失败门槛（可拔插）。