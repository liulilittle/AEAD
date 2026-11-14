# SP421 — `aead_cpu_has` 的 mask 语义审查

## 背景

SP420 候选——`aead_cpu_has` 的位掩码语义。

## 一、排查结论

- **定义**（`src/core/aead_cpu.c:859-868`）：
  - `mask == 0` → 1（空集恒真）；
  - 否则 `(features & mask) == mask`（**全包含**语义）；
- **调用方**（20+ 处）：
  - `aead_aegis.c:838,845,851`——AVX512/AVX2+VAES/AESNI 门控；
  - `arm/gcm_ce.c:121`、`ghash_pmull.c:189`、`poly1305_neon.c:211`
    ——NEON/PMULL 门控；
  - `aead_dispatch.c:371,427`——NEON+PMULL 硬件判定；
  - `soft/bn_soft.c:861`——ADX+BMI2；
  - `soft/digest_api.c:162-231`——SHA/AVX2/BMI/AVX512/PPC 门控；
- **一致性**：所有调用方用位或组合，语义为"全部特性可用"；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `mask == 0` → 1 的契约（SP363 已确认 `cpu_has` mask==0→1）；
- 未验证 20+ 处调用的具体特性组合（抽查 3 处均合理）。
