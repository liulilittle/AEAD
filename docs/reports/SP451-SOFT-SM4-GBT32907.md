# SP451 — soft SM4 (GB/T 32907-2016) 实现审查

## 背景

SP450 候选——soft SM4 实现（此前只审了 selftest 向量，未审具体实现）。

## 一、排查结论

- **`aead_sm4_expand_key`**（`src/soft/sm4_soft.c`）：
  - fk[4] = a3b1bac6, 56aa3350, 677d9197, b27022dc（GB/T 32907 固定参数）；
  - 32 轮，每轮 t = k1^k2^k3^ck(i)，next = k0 ^ L(Tau(t))，寄存器移位；
  - `aead_secure_zero(k, sizeof(k))` 清零中间密钥；
- **`aead_sm4_encrypt_block_soft`**：load_rk → crypt → secure_zero(w)；
- **`aead_sm4_decrypt_block_soft`**：load_rk → 将 32 轮密钥反序 → crypt → secure_zero(w)；
- **核心原语**：aead_sm4_rotl / tau / l / l_key / ck / load_rk / crypt 均存在；
- **独立验证**（C 编译，真实编译器）：
  - GB/T 32907-2016 KAT（key/pt=`0123456789abcdeffedcba9876543210` → ct=`681edf34d206965e86b3e94f536e4246`）**OK**；
  - encrypt→decrypt 往返 **OK**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_sm4_tau`/`l` 的 S-box 与标准表一致（KAT 已通过，间接覆盖）；
- 未验证常量时间（tau 用 S-box 查表，非 constant-time，文档已说明这是已知限制，由 GFNI/NEON 后端提供 constant-time 路径）；
- 未验证 `aead_sm4_ctr_soft`。
