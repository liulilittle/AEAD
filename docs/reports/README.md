# docs/reports — 验证/审计报告镜像（入库）

## 为什么存在

`build/` 在 `.gitignore` 中（构建产物目录）。2026-11-14 树重建时，`build/` 下的
`SP*.md` 验证报告（245 份）全部丢失——它们无版本控制。本轮从 opencode.db 的
write 记录恢复，并镜像到本目录**入库**，防止再次丢失。

## 内容

| 项 | 数 |
| --- | --- |
| `SP*.md` 报告 | 245 |
| `ACCEPTANCE.md.recovered-fragment.txt` | 1（部分恢复，25 行分片） |
| 非 SP 报告 | 4：`DELIVERY-GAP-AUDIT.md`、`DIGEST-TIER-REGRESSION.md`、`R12-PERF-STATUS.md`、`SHA3-BACKEND-WIRING.md` |
| 本 README | 1 |

## 来源与完整性

- 来源：opencode.db（`part` 表的 `write` 工具记录，取每个文件的最长内容版本）。
- 覆盖：SP213–SP457 的验证/审计报告（db 有 write 记录的全部）。
- 已知不完整：
  - `ACCEPTANCE.md` 仅恢复 25 行分片（offset 268-292）；db 无完整 write。
  - `delivery.md`、`RISCV-KERNEL-PERF.md` 无 read/write 记录，**不可恢复**。
- 每份报告内的哈希锚为**产出时刻**的值，与当前树可能不同（报告是历史快照）。

## 使用

- `SP*.md` 是**只读历史档案**：内容反映产出时刻的验证状态，不作为当前树的事实断言。
- 非 SP 报告分两类：
  - `DELIVERY-GAP-AUDIT.md` 是**活文档**，其结论由
    `scripts/audit_delivery_gaps.py` 断言锚定到当前代码事实（该脚本失败即报告过期）。
  - `DIGEST-TIER-REGRESSION.md`、`R12-PERF-STATUS.md`、`SHA3-BACKEND-WIRING.md`
    仍是历史快照，与 `SP*.md` 同口径。
- 当前树的验证状态以 `build/`（重新生成）与 ctest/SP241 链为准。
- 如需重新生成某报告，运行对应 `scripts/*.sh` 或 `tests/**/*.sh`。
