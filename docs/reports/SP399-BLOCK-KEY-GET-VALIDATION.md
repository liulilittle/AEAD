# SP399 — `block_key_get` 的 `want_sm4` 校验审查

## 背景

SP397 未验证项——`block_key_get` 的 cipher/want_sm4 一致性。

## 一、排查结论

- **定义**（`src/core/aead_block_api.c:34-74`）：
  1. `key == NULL` → `ERR_NULL_PTR`；
  2. `!aead_hdr_valid(key, KEY)` → `ERR_CTX_CORRUPT`；
  3. `cipher == SM4`：`!want_sm4` → `ERR_STATE`；否则 `is_sm4=1`、
     `rounds=32`；
  4. `cipher ∈ {AES_128/192/256}`：`want_sm4` → `ERR_STATE`；
     否则 `is_sm4=0`、`rounds=h->rounds`，且 **rounds ∈ {10,12,14}**
     否则 `ERR_CTX_CORRUPT`；
  5. 其他 cipher → `ERR_STATE`；
  6. poison 后端 → `ERR_INTERNAL` + `note_use`；
- **9/9 向量正确**（Python 模型）：SM4/AES 正向、交叉拒绝、坏
  rounds、不支持 cipher；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_hdr_valid` 的完整校验（SP373 已确认）；
- 未验证 `AEAD_SM4_ROUNDS` 的实际值（模型用 32，需确认）；
- 未验证 poison 后端的测试覆盖（SP369 已确认钩子）。
