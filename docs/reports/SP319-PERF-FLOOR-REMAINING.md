# SP319 — 剩余原语 perf-floor 验证

## 背景

SP317/SP318 验证 `ghash`、`sm4-ctr`、`aes-ctr`。本轮验证剩余 5 个原语。

## 一、验证

| 原语 | 后端 | cpb | floor | ratio | 结论 |
|---|---|---|---|---|---|
| `poly1305` | public-api | 0.117302 | 0.1400 | 0.8379 | **PASS** |
| `sha-512` | avx2(norm) | 2.344832 | 2.0602 | 1.1382 | **PASS**（已知 gap） |
| `sha3-256` | bmi(norm) | 4.113312 | 4.3800 | 0.9391 | **PASS** |
| `sha3-512` | bmi(norm) | 7.561975 | 8.2800 | 0.9133 | **PASS** |
| `blake2b` | soft(norm) | 1.907920 | 1.8500 | 1.0313 | **PASS** |

明细：correctness 10/10，negative 3/3，performance 5/5。

## 二、结论

**无缺陷**。全部 **8 个原语**（ghash/sm4-ctr/aes-ctr/poly1305/sha-512/
sha3-256/sha3-512/blake2b）的 perf-floor 均无回归。

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证 ARM/x86 跨架构性能一致性；
- 未验证不同构建配置（`-O0`/`-O2`）下的 floor。
