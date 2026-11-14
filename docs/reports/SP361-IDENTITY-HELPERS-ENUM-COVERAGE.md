# SP361 — 身份 helper 枚举覆盖审查（cipher/mode/backend）

## 背景

SP360 同族——审查 `aead_cipher_name` / `aead_mode_name` / `aead_backend_name`
三张 switch 表与枚举的一致性，以及 `aead_cipher_block_size` / `aead_cipher_key_size` /
`aead_cipher_key_len_ok` 的域行为。

## 一、排查结论

- **枚举**（`include/aead/aead_common.h:212-274`）：
  - `aead_cipher`：6 值 + COUNT（`:212-220`）；
  - `aead_mode`：16 值 + COUNT（`:228-246`）；
  - `aead_backend`：13 值 + COUNT（`:253-274`）；
- **switch 覆盖**（`src/core/aead_core.c:269-323`）：
  - `aead_cipher_name`：6/6（无遗漏/多余/重复 + default）；
  - `aead_mode_name`：16/16（同上）；
  - `aead_backend_name`：13/13（同上）；
- **域行为**（`src/core/aead_core.c:214-267`）：
  - `aead_cipher_block_size`：AES/SM4→16、ChaCha20→64、NONE/未知→0；
  - `aead_cipher_key_size`：16/24/32、SM4→16、ChaCha20→32、NONE/未知→0；
  - `aead_cipher_key_len_ok`：AES 接受 16/24/32（注释 `:247-252` 说明 AES 接受
    全部定义长度），SM4/ChaCha20 仅本长度，未知→0；
- **测试覆盖**（`tests/soft/test_core_utils.c:329-387`）：
  - 三张 name 表：全枚举遍历 + 未知值 `"unknown"` + 非 NULL；
  - `block_size`/`key_size`：全枚举 + NONE + 未知→0；
  - `key_len_ok`：AES 16/24/32 接受、15/20 拒绝、SM4/ChaCha20 边界；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_ctx_kind_name`/`aead_ctx_state_name`（0 处引用，疑似不存在）；
- 未验证 `aead_cipher_key_len_ok` 的 AES「接受全部长度」是否与 `key_size` 的
  「返回规范长度」契约一致（注释已说明，属设计意图）。
