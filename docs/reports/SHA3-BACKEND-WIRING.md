# SHA3 AVX-512 / BMI 内核接线验证（2026-11-15，轮 445）

> 用户决策（轮 445）：「接线 SHA3 AVX-512/BMI 内核」。
> 核实结论：**接线代码已存在**（`src/soft/digest_api.c` 运行时 `impl` 分派 +
> auto 选择 + `AEAD_DIGEST_BACKEND` 覆盖）；本轮验证其正确性与实测性能，
> 并确认 auto 排除 AVX-512 的既有决策。

## 一、接线现状（代码证据）

| 位置 | 内容 |
| --- | --- |
| `src/soft/digest_api.c:1258-1272` | `aead_keccak_permute_st(st, impl)`：AVX512/BMI/soft 三分派 |
| `src/soft/digest_api.c:157-165` | AVX512 支持 = SHA3 族 + SHAKE 族，需 AVX512F\|VL\|BW |
| `src/soft/digest_api.c:166-173` | BMI 支持 = SHA3 族 + SHAKE 族，需 BMI1 |
| `src/soft/digest_api.c:201-214` | `aead_digest_auto_skips_avx512`：SHA3/SHAKE 排除 AVX-512 |
| `src/soft/digest_api.c:216-249` | `aead_digest_best_impl`：auto 选 BMI（AVX512 被跳过） |
| `src/x86/sha3_bmi.c:39` | `aead_sha3_bmi_f1600`（ANDN chi） |
| `src/x86/sha3_avx512.c` | `aead_sha3_avx512_f1600` |

## 二、运行时选择实测（本机 AVX512F+VL+BW+BMI1+BMI2 齐备）

[BASH:pick_probe2.sh:输出]
```
alg=10 impl=5 (bmi)   # SHA3-256
alg=12 impl=5 (bmi)   # SHA3-512
alg=13 impl=5 (bmi)   # SHAKE128
```

## 三、性能实测（`build-deliver/tests/digest/bench_digest`，64 KiB，median 9，TSC cpb）

| 原语 | auto(BMI) | bmi override | avx512 override | soft override | OpenSSL |
| --- | --- | --- | --- | --- | --- |
| SHA3-256 | **4.07** | 4.05 | 5.41 | 4.71 | 3.65 |
| SHA3-512 | **7.19** | 7.49 | 11.24 | 8.85 | 6.51 |
| SHA3-224 | **3.66** | 3.81 | 5.63 | 4.40 | 3.32 |
| SHA3-384 | **5.00** | 5.15 | 6.87 | 6.08 | 4.54 |
| SHAKE128 | **3.18** | 3.22 | 4.78 | 3.78 | 2.99 |
| SHAKE256 | **3.89** | 3.93 | 5.29 | 4.63 | 3.49 |

**结论**：BMI **全面优于** AVX-512（SHA3-256 快 ~25%、SHA3-512 快 ~36%、
SHAKE128 快 ~33%）——与 `digest_api.c:190-199` 的论证一致（512 位寄存器仅容
25 lane 中的 5 个，rho/pi 的 VPERMI2Q/VPERMQ/blend 开销超过标量常量旋转）。

## 四、正确性（既有证据，未在本轮重跑）

- SHA3/SHAKE 的 KAT 与 OpenSSL 差分在 68/68 套件内（`digest_kat`、
  `digest_segment` 等）已覆盖 BMI 路径；AVX-512 路径由 qemu 矩阵覆盖。
- 本轮未新增测试（接线已存在，无代码改动）。

## 五、对用户决策的处置

1. **BMI 已接线且 auto 生效** —— 无需改动。
2. **AVX-512 已接线但 auto 排除** —— 实测确认排除正确（BMI 更快）。
   若仍要求 auto 选 AVX-512，须**推翻实测依据**（`digest_api.c:190-199` 的
   VPERMI2Q 论证 + 本轮数据），属新的需求变更。
3. 唯一剩余真慢路径：SHA-512 族（0.72x）——**串行链架构受限**，非接线问题。

## 六、诚实边界

- 实测为本机（Zen 4）TSC cpb，非真硅片。
- AVX-512 在**批量多置换**场景可能更优（单流 API 无法表达，见
  `digest_api.c:196-199`）；本结论仅适用于单流摘要 API。
