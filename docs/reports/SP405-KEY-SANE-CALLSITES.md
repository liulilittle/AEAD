# SP405 — `aead_key_sane` 调用方覆盖审查

## 背景

SP404 候选——`aead_key_sane` 的调用方与安全默认。

## 一、排查结论

- **定义**（`src/core/aead_core.c:425-429`）：
  `key_ctx != NULL && aead_hdr_sane(key_ctx) &&
  aead_ctx_kind_of(key_ctx) == AEAD_CTX_KIND_KEY`；
- **调用方**（3 处，均为公开访问器）：
  | 访问器 | 失败返回 |
  |---|---|
  | `aead_key_cipher:433` | `AEAD_CIPHER_NONE` |
  | `aead_key_backend:441` | `AEAD_BACKEND_AUTO` |
  | `aead_key_rounds:449` | `0u` |
- **安全默认**：全部失败路径返回"空"值（NONE/AUTO/0），不泄漏；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_key_clear` 是否也应经 `aead_key_sane`（`:455-461` 仅
  检查 NULL 后 `secure_zero`——对损坏 key 也安全清零，语义正确）；
- 未验证 3 个访问器的测试覆盖（SP375 已确认）。
