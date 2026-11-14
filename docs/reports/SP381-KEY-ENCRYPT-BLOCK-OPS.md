# SP381 — `aead_key_encrypt_block` ops 调用与 `secure_zero` 覆盖审查

## 背景

SP380 同族——核对 `aead_key_encrypt_block` 的 ops 调用签名与
`aead_backend_ops` typedef 一致，并清点 `aead_secure_zero` 覆盖。

## 一、排查结论

- **ops 调用签名**（`src/core/aead_key.c:68-93`）：
  - SM4：`ops->sm4_encrypt_block(out, in, rk)` — 3 参数，与 typedef
    `(out[16], in[16], rk)` 一致；
  - AES：`ops->aes_encrypt_block(out, in, rk, (unsigned)h->rounds)` —
    4 参数，与 typedef `(out[16], in[16], rk, rounds)` 一致；
- **soft 回退签名**：soft AES 4 参数、soft SM4 3 参数，与 ops 一致；
- **`aead_secure_zero` 覆盖**：914 处调用，覆盖 20+ 文件（`src/aead/`、
  `src/core/`、`src/modes/`、`src/arm/`、`src/x86/`、`src/soft/` 等）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 914 处 `secure_zero` 调用是否覆盖全部密钥材料路径（需逐路径核对）；
- 未验证 soft 回退函数定义在 `src/soft/` 的实际位置（仅确认签名一致）。
