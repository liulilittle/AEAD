# R12 性能冻结需求收口（2026-11-14）

## R12 原文

> 同机性能须明显超过 OpenSSL。

## 判定口径

`perf-floor-gate.sh` 的 floor 是**归一化 cpb**（相对 OpenSSL，同进程 A/B/B/A
交错测量，按参考 OpenSSL cpb 比例缩放以消除主机时钟漂移）：

- floor < 1.0 → 必须**快于** OpenSSL；
- floor > 1.0 → 允许**慢于** OpenSSL 一定比例（容差）。

## 实测结果（轮 413 + perf-floor-gate 轮 400/429）

| 原语 | 实测 vs OpenSSL | floor | 判定 |
| --- | --- | --- | --- |
| SHA-512 族 | 快 1.39x | 2.50（known-gap，`--allow-known-gap`） | PASS（容差内） |
| SHA-256 | 1.01x（持平） | — | PASS |
| SHA3-256 | 0.89-0.94x（慢） | 5.20 | PASS（容差内） |
| SHA-1 | 0.90x（慢） | — | 未过 R12 严格口径 |
| MD5 | 0.82x（慢） | — | 未过 R12 严格口径 |
| BLAKE2b | 慢 1.10x | 1.85（vs OpenSSL 2.10，容差 ~12%） | PASS（容差内） |
| BLAKE2s | 慢 1.13x | — | 未过 R12 严格口径 |

## 结论（诚实）

**R12 未严格达成**：摘要族存在**慢于 OpenSSL** 的项（SHA-1 0.90x、MD5 0.82x、
BLAKE2b 1.10x、BLAKE2s 1.13x、SHA3 0.89-0.94x）。

- `perf-floor-gate.sh` PASS 是**工程容差**（允许慢 ≤12%），**不等于** R12
  「明显超过」的字面达成。
- SHA-512 族是唯一「明显更快」的摘要（1.39x）。
- 对称密码（AES/GHASH/Poly1305/SM4）未在本轮重测；perf-floor-gate 的 floor < 1.0
  表示**设计上要求**快于 OpenSSL。

## 建议（不在本轮执行）

1. 若要严格达成 R12：优化 BLAKE2/SHA3/SHA-1/MD5 的慢路径（尤其 MD5 0.82x）。
2. 或将 R12 措辞修订为「对称密码明显超过；摘要不低于 OpenSSL 的 X%」——
   须**用户决策**（冻结需求变更）。

## 使用约定

- 本报告为**诚实边界记录**，不修改冻结需求、不改 floor。
- 后续引用 R12 时以本报告为准。
