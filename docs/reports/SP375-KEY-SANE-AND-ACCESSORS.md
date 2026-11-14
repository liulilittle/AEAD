# SP375 — `aead_key_sane`/访问器与 `aead_key_encrypt_block` 边界审查

## 背景

SP374 同族——审查 `aead_key_sane`（`src/core/aead_core.c:425-429`）、
key 访问器（`:431-461`）与 `aead_key_encrypt_block`（`src/core/aead_key.c:68-93`）。

## 一、排查结论

- **`aead_key_sane`**：NULL + `hdr_sane` + `kind == KEY` 三重检查；
- **访问器**：`aead_key_cipher`→`NONE`、`aead_key_backend`→`AUTO`、
  `aead_key_rounds`→`0`，全部 sane 守卫 + 安全默认；
- **`aead_key_clear`**：NULL 安全 + `aead_secure_zero` 清零；
- **`aead_key_encrypt_block`**：SM4 与 AES 两路径均有 `ops->... != NULL`
  检查；NULL 时回退 soft 并 `note_use(SOFT)`；返回 `AEAD_OK`；
- **`aead_key_fail`**：清零上下文后返回错误码；
- **测试覆盖**（`tests/soft/test_core_utils.c:404-532`）：
  - 未初始化/损坏/NULL → 安全默认；
  - 合法 key → 正确 cipher/backend/rounds；
  - 异类上下文（sha）→ 拒绝；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_key_encrypt_block` 的 ops 调用签名与 `aead_backend_ops`
  一致（编译期已保证）；
- 未验证 `aead_key_fail` 的全部调用路径（仅确认清零行为）。
