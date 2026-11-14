# R12 性能冻结需求收口（2026-11-14，轮 444 权威口径重写）

> **两轮更正**：
> - 轮 443：纠正 `ratio = ours_cpb/openssl_cpb` 方向（<1 更快）。
> - 轮 444：改用**项目权威文档** `docs/performance.md`（事故前实测）的
>   **吞吐比**口径（`docs/performance.md:648-650`：Ratio = throughput(ours)/
>   throughput(OpenSSL)，**<1.00 = 我们更慢**）。

## R12 原文

> 同机性能须明显超过 OpenSSL。

## 权威实测（`docs/performance.md` §5，1 MiB 列）

| 算法 | Ours | OpenSSL | Ratio | 文档判定 |
| --- | --- | --- | --- | --- |
| MD5 | 3.24 | 2.69 | 0.83x | **slower** |
| SHA-1 | 1.16 | 1.07 | 0.92x | **slower** |
| SHA-256 | 1.11 | 1.13 | 0.98-0.99x | level |
| SHA-384 | — | — | 0.67x | **slower** |
| SHA-512 | 3.42-3.69 | 2.29-2.52 | 0.66-0.68x | **slower** |
| SHA3-256 | 6.40 | 4.15 | 0.65x | **slower** |
| SHA3-512 | 12.74 | 7.85 | 0.62x | **slower** |
| SHAKE128/256 | — | — | 0.76x/0.74x | **slower** |
| **BLAKE2b** | 1.87-2.07 | 2.06-2.25 | **1.08-1.11x** | **faster** |
| **BLAKE2s** | 3.2196 | 3.6115 | **0.89x** | **faster** |

## 结论（诚实）

**R12「明显超过 OpenSSL」在摘要族字面未达成**：

- **更快**：BLAKE2b（1.08-1.11x）、BLAKE2s（0.89x）。
- **持平**：SHA-256（0.98-0.99x）。
- **更慢**：MD5、SHA-1、SHA-384、SHA-512 族、SHA3 族、SHAKE 族。

慢的根因（文档已判定，非实现缺陷）：

- SHA-512：80 轮串行链，**吞吐受限**；2 流交织原型实测 1.00-1.03x（无增益，
  整数 ALU 已饱和）——**架构性缺口**（单流 API）。
- SHA3/Keccak：`sha3_avx512` / `sha3_bmi` 内核**刻意不接线**（与 BLAKE2 AVX2、
  PPC vshasigmaw 同型决策，见 ACCEPTANCE 片段）。
- BLAKE2：**无 SIMD 后端**（`src/soft/blake2_soft.c` 纯标量；AVX2 未接线）。

## 对称密码（gate 口径，均 <1.00）

| 原语 | ratio | floor | 判定 |
| --- | --- | --- | --- |
| aes-128-ctr | 0.9097 | 0.1300 | 快于 OpenSSL |
| ghash | 1.0064 | — | 持平 |
| poly1305 | 0.8379 | 0.1400 | 快于 OpenSSL |
| sm4-ctr | 1.0029 | 0.6644 | 持平 |

## 建议（须用户决策，G1）

1. **接线已存在内核**（SHA3 AVX-512/BMI）——属 SP90 同型决策，是否推翻须用户定。
2. **实现 BLAKE2 AVX2 后端**（BLAKE2b G 函数各字独立，文档 §5.3 指出可向量化）。
3. **修订 R12 措辞**为「对称密码明显超过；摘要族 BLAKE2 超过、SHA-2 持平、
   SHA-3/SHA-512 不低于 OpenSSL 的 X%」——冻结需求变更，须用户授权。

## 使用约定

- 本报告为**诚实边界记录**，不修改冻结需求、不改 floor。
- 后续引用 R12 时以本报告（轮 444 权威口径）为准。
