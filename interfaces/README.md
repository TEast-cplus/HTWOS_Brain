# Robot OS V1.0 接口资产（HTW-ROS-STD-001 §3 / §17）

本目录为**跨进程、跨语言**共享契约，与 `services/*` 中的 C++ 实现保持一致语义。

| 子目录 | 规范章节 | 说明 |
| --- | --- | --- |
| [`cpp/`](cpp/) | §3.2 C++ Interface | 公共请求字段、错误信封、版本常量 |
| [`proto/`](proto/) | §3.1 Protobuf | **权威** `htwos/**/v1/*.proto`（10 文件）；`python scripts/architecture/sync_contract_proto.py` |
| [`cpp/include/htwos/contract/`](cpp/include/htwos/contract/) | §3.2 C++ Contract 头 | 仅 type alias + 版本常量，链接 `htwos::contract_proto` |
| [`contracts/`](contracts/) | §15 七大 Contract | 各 Contract 字段清单与 JSON Schema 索引 |

**版本规则：** 不兼容变更升主版本；Capability / Skill / Model 等见各服务 `GET /v1/health` 的 `contract` 字段。