# SP450 — `aead_aes_*` soft 实现（FIPS-197）审查

## 背景

SP449 候选——soft AES 实现（此前只审查了 selftest 向量，未审查具体实现）。

## 一、排查结论

- **`aead_aes_expand_key`**（`src/soft/aes_soft.c`）：
  - nk = key_len/4（4/6/8）；nr = nk+6（10/12/14）；total = 4*(nr+1) 字；
  - rcon[11] 正确（00,01,02,04,08,10,20,40,80,1b,36）；
  - sub-word 旋转 + sbox + rcon；256 位（nk=8）额外 sub-word sbox；
  - `*rounds = nr`；
- **`aead_aes_encrypt_block_soft`**：
  - AddRoundKey(0) → [SubBytes+ShiftRows+MixColumns+AddRoundKey]*(rounds-1) →
    SubBytes+ShiftRows+AddRoundKey(rounds)；
- **`aead_aes_decrypt_block_soft`**：
  - AddRoundKey(rounds) → [InvShiftRows+InvSubBytes+AddRoundKey(r-1)+
    InvMixColumns]*(rounds-1→1) → InvShiftRows+InvSubBytes+AddRoundKey(0)；
- **8 个辅助原语全部存在**：add_round_key/sub_bytes/shift_rows/mix_columns/sbox/
  inv_shift_rows/inv_sub_bytes/inv_mix_columns；
- **独立验证**（C 编译，真实编译器）：
  - AES-128 FIPS-197 KAT（key 000102..0f → ct 69c4e0d8..c55a）**OK**；
  - encrypt→decrypt 往返 **OK**；
  - rounds：16→10，24→12，32→14 **OK**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 AES-192/256 的 KAT（轮数正确但未独立计算密文）；
- 未验证 `aead_aes_sbox`/`inv` 的 GF 逆计算与标准 sbox 一致（需独立 sbox 表）；
- 未验证常量时间（每步 branch-free，循环上限编译期常数，需反汇编确认）。
