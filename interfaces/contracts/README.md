# 七大核心 Contract 索引（§15）

| Contract | 工程落点 | 验收文档 |
| --- | --- | --- |
| Process | [`processes/`](../../processes/) + [`deployment/`](../../deployment/) | [`docs/test/V1_ACCEPTANCE_MATRIX.md`](../../docs/test/V1_ACCEPTANCE_MATRIX.md) |
| C++ Interface | [`interfaces/cpp/`](../../interfaces/cpp/) | 各服务单元测试 |
| Capability | `services/capability_service_cpp` | [`docs/capability_service/`](../capability_service/) |
| Skill | `services/skill_service/cxx` | `services/skill_service/docs/` |
| Model | `services/model_runtime_cpp` | [`docs/model_runtime/`](../model_runtime/) |
| Action | `services/control_service_cpp` + [`action-contract.md`](action-contract.md) | [`docs/control_service/`](../../docs/control_service/) |
| Safety | `services/control_service_cpp` + [`safety-contract.md`](safety-contract.md) | [`docs/control_service/`](../../docs/control_service/) |

Process Manifest JSON Schema 见 [`process_manifest.schema.json`](process_manifest.schema.json)。

**Protobuf ↔ 九进程：** [`process_proto_mapping.md`](process_proto_mapping.md) · [`deployment/process_contract_mapping.json`](../../deployment/process_contract_mapping.json)