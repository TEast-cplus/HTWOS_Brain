# Robot OS V1.0 — Protobuf Contract（工程权威源）

**规范：** HTW-ROS-STD-001 §3.1 · 字段编号冻结见 `SHA256SUMS.txt`

| 资产 | 说明 |
| --- | --- |
| `htwos/**/v1/*.proto` | 跨模块消息与 gRPC Service（M1–M8 + EventBus） |
| `CONTRACT_CATALOG.md` | 63 个 RPC 索引 |
| `scripts/validate.sh` | `protoc` 校验与 C++ 消息生成冒烟 |

## 同步自文档包

首次克隆或更新 `docs/Robot_OS_V1.0_Protobuf_` 后执行：

```bash
python scripts/architecture/sync_contract_proto.py
```

`docs/Robot_OS_V1.0_Protobuf_/robot_os_v1_proto` 为**导出归档**；**以本目录为准**参与 CMake 与代码生成。

## C++20 消费方式

1. 链接 CMake 目标 `htwos_contract_proto`（及可选 `htwos_contract_grpc`）。
2. 业务代码 **仅** 通过 [`../cpp/include/htwos/contract/`](../cpp/include/htwos/contract/) 引用生成类型，禁止在服务内重复定义同名领域 struct。
3. HTTP JSON 边界使用 `google::protobuf::util::JsonStringToMessage` / `MessageToJsonString` 或后续 `htwos::contract::json` 适配层。

## 九进程映射

见 [`../../deployment/process_contract_mapping.json`](../../deployment/process_contract_mapping.json) 与 [`../../interfaces/contracts/process_proto_mapping.md`](../../interfaces/contracts/process_proto_mapping.md)。