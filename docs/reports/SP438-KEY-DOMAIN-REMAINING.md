# SP438 — `aead_key_*` 域剩余函数审查

## 背景

SP437 候选——key 域剩余函数。

## 一、排查结论

- **`aead_key_init_ex`**（`src/core/aead_key.c`）：
  - NULL → 立即 `secure_zero(key_ctx)` → 参数校验（cipher 范围 +
    NONE/CHACHA20 排除 + key_len）→ `aead_backend_resolve`；
  - SM4/AES 分支密钥扩展 → `aead_hdr_init`；
  - H = E(K, 0^128) → `aead_key_dbl` 派生 L*/L$ → 拷贝 H/L*/L$ +
    CMAC K1/K2（同一派生，避免冗余 E(K,0)）；
  - 全路径清零：key_ctx + zero + h + lstar + ldol（5 处）；
- **`aead_key_dbl`**（`src/core/aead_key.c`）：GF(2^128) 加倍，
  msb 提取 + 掩码 + 0x87 约减；Python 模拟 5/5 向量与参考一致；
- **`aead_key_fail`**：`secure_zero(key_ctx)` + 返回 st；
- **`aead_key_clear`**：NULL 检查 + `secure_zero(key_ctx)`；
- **`aead_key_sane`**：NULL + `aead_hdr_sane` + kind==KEY；
- **`aead_key_encrypt_block`**：SM4/AES 分支 + soft 回退 +
  `note_use(SOFT)`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_key_dbl` 与 `aead_dbl_128` 的重复实现问题（SP411 已记录）；
- 未验证 `aead_key_encrypt_block` 的 `h->rounds` 与实际调度轮数一致性；
- 未验证 `aead_hdr_init` 的 kind/backend/rounds 写入顺序（SP423 已覆盖）。
