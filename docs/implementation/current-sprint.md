# 当前迭代（自动维护）

| 字段 | 值 |
| --- | --- |
| 迭代 | Sprint-M4 |
| 依据 | `docs/design/开发.md`、`HTWOS架构基线冻结与开发治理规范.doc` |
| 目标 | 完成治理准入 + Skill→Capability 接线 |

## 本迭代任务

| ID | 状态 | 内容 | 验收 |
| --- | --- | --- | --- |
| G0-01 | 完成 | `AGENTS.md`、`system-baseline-v1.0.md`、`module-ownership.md` | 文档进库 |
| G0-02 | 完成 | `.cursor/rules/00～02` 基线规则 | Cursor 可读 |
| G0-03 | 完成 | `scripts/architecture/check_dependency_whitelist.py` | exit 0 |
| M2-01 | 完成 | Task 编排器 HTTP 链 | IT-11/12 |
| M3-01 | 完成 | Skill Runtime `invoke` Capability | IT-13 |
| M3-02 | 完成 | Gateway 走完整 E2E（IT-14） | IT-14 |
| M4-01 | 完成 | Control Action Pipeline + Safety 恢复/限速 | IT-15/16、CTL-UT-03～05 |
| GAP-01 | 完成 | 《设计思路》查缺补漏：缺口表、M7 仲裁、L3 `INTERRUPTED`、proto 同步 | `py -3 scripts/architecture/check_design_alignment.py` |

## 下一迭代建议

1. 按 [`DESIGN_ALIGNMENT_GAP.md`](DESIGN_ALIGNMENT_GAP.md) 推进 D-02/D-04/D-10（M8 下发电、permit_token、JSON→proto）  
2. Intelligence 对接 Model（非占位 plan）  
3. Provider 真机/仿真分流与 Capability 联调

变更记录：[`development-log.md`](development-log.md)