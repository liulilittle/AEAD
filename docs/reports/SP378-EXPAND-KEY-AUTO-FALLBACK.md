# SP378 — `expand_key_auto` 回退逻辑与契约审查

## 背景

SP377 同族——审查 `src/core/aead_key_expand.c` 的 AES/SM4 密钥编排
分派与回退逻辑。

## 一、排查结论

- **AES 分派**（`:33-62`）：
  - x86 switch 覆盖全部 5 个加速后端（AESNI/AVX2/VAES/AVX512/GFNI）；
  - **GFNI 门控**：`aead_backend_available(AEAD_BACKEND_GFNI)` 后才走
    `aead_aes_expand_key_gfni`；
  - 否则回退 `aead_aes_expand_key`（portable）；
- **SM4 分派**（`:93-106`）：
  - RISC-V ZKSED 门控（`aead_riscv_zkn_available() & AEAD_RV_ZKSED`）；
  - 满足时走 `aead_riscv_zkn_sm4_expand_key`；
  - 否则回退 `aead_sm4_expand_key`（portable）；
- **契约**：SM4 加速 schedule 与 portable **字节一致**（文档明示），
  由 `tests/sp4/test_sp4.c` 差分 + 执行计数断言固定；
- **加速 schedule 定义存在**：`aead_aes_expand_key_gfni`
  （`src/x86/aes_keygen_gfni.c:65`）、`aead_riscv_zkn_sm4_expand_key`
  （`src/sp4/riscv64_zkn.c:519`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 GFNI schedule 与 portable 的字节一致性（无独立差分复现）；
- 未验证 RISC-V ZKSED 门控在真实硬件上的行为（需 RISC-V 构建）。
