# SP318 — 扩展 perf-floor-gate 验证（`sm4-ctr` + `aes-ctr`）

## 背景

SP317 验证 `ghash` 的 perf-floor。本轮扩展到 `sm4-ctr` 与 `aes-ctr`。

## 一、验证

| 原语 | cpb | floor | ratio | 结论 |
|---|---|---|---|---|
| `sm4-ctr` | 0.666323 | 0.6644 | 1.0029 | **PASS** |
| `aes-128-ctr` | 0.118267 | 0.1300 | 0.9097 | **PASS** |

明细：correctness 10/10，negative 3/3，performance 2/2。

## 二、结论

**无缺陷**。两个原语的性能 floor 均无回归。

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证其他原语（`aes-cbc`、`sm4-cbc`、`sha-256` 等）；
- 未验证 ARM/x86 跨架构性能一致性。
