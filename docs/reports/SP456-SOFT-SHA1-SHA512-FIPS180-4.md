# SP456 — soft SHA-1 / SHA-512 (FIPS 180-4) 实现审查

## 背景

SP455 候选——soft SHA-1/SHA-512 实现（此前未审过）。

## 一、排查结论

- **SHA-1**（`src/soft/sha1_soft.c`）：
  - `aead_sha1_block`（50 行）：w[0..15]=load_be32，w[16..79]=rotl1(w[i-3]^w[i-8]^w[i-14]^w[i-16])；
    80 轮 f/k 分四段（Ch/Parity/Maj/Parity，K=0x5a827999/0x6ed9eba1/0x8f1bbcdc/0xca62c1d6）；
    a=rotl5(a)+f+e+k+w，状态滚动+累加；
  - `aead_sha1_compress`（7 行）：block + secure_zero(w)；
  - `aead_sha1_compress_bulk`（11 行）：多块 + secure_zero(w)；
  - 匹配 FIPS 180-4 §6.1；
- **SHA-512**（`src/soft/sha512_soft.c`）：
  - `aead_sha512_block`（24 行）：`AEAD_SHA512_LOAD` + `AEAD_SHA512_BODY`（80 轮，宏展开 Ch/Maj/Σ0/Σ1）；
    状态累加；
  - `aead_sha512_compress`（7 行）：block + secure_zero(w)；
  - `aead_sha512_compress_bulk`（11 行）：nblocks==0 早退 + 多块 + secure_zero(w)；
  - 匹配 FIPS 180-4 §6.4（宏展开为 10 个 R8，其中 R8S 带调度，第一个 R8 不带调度）；
- **独立验证**（C 编译，真实编译器）：
  - SHA-1("abc") → `a9993e364706816aba3e25717850c26c9cd0d89d` **OK**；
  - SHA-512("abc") → `ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f` **OK**；
- **注意**：本轮两次因手工抄写 `want[]` 数组出现笔误（SHA-1 字节 7-8/17-19，SHA-512 字节 7-8/63），导致伪 FAIL；改用 Python `hashlib` 生成精确数组后全部通过。实现本身无缺陷；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 SHA-1/SHA-512 多块消息的填充与长度字段（`aead_sha1_update`/`aead_sha512_update` 逻辑，位于 digest_api.c）；
- 未验证常量时间（所有操作 branch-free，但需反汇编确认编译器未引入分支）；
- 未验证 `aead_sha512_compress_bulk` 的 nblocks==0 早退与多块行为。
