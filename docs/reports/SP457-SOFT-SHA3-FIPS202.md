# SP457 — soft SHA-3 / Keccak-f[1600] (FIPS 202) 实现审查

## 背景

SP456 候选——soft SHA-3 实现。

## 一、排查结论

- **`aead_keccak_f1600`**（`src/soft/sha3_soft.c`，101 行）：
  - 24 轮，每轮 theta（列奇异性，D[x]=C[x-1]^rotl(C[x+1],1)）、rho+pi（24 路径，显式滚动）、chi（行式，25 路线按 5 组）、iota（state[0]^=rndc[round]）；
  - 完全匹配 FIPS 202 Keccak-f[1600] 规范；
  - `aead_keccak_rndc[24]` 常量表正确（0x0000000000000001..0x8000000000008080）；
- **调用方**：`src/soft/digest_api.c` `aead_keccak_permute_st` 选择 x86_64 AVX512/BMI / ARM64 FEAT_SHA3 / portable；
- **独立验证**（C 编译，真实编译器）：
  - FIPS 202 SHA3-256("abc") → `3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532` **OK**；
- **注意**：本轮两次因手工抄写 `want[]` 数组出现笔误，导致伪 FAIL；实现本身无缺陷；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 SHA3-224/384/512（不同输出长度）；
- 未验证 Shake-128/256（可变长度输出）；
- 未验证常量时间（Keccak 操作 branch-free，但需反汇编确认编译器未引入分支）；
- 未验证 digest_api.c 中的 Keccak sponge absorb/squeeze 层（`aead_keccak_update` 等）。
