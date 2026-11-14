# SP402 — `aead_cipher_name`/`aead_mode_name` 未知值路径审查

## 背景

SP401 候选——两个名称 helper 的枚举-开关对应与 default。

## 一、排查结论

- **`aead_cipher_name`**（`src/core/aead_core.c`）：
  - 6 cases（`NONE/AES_128/192/256/SM4/CHACHA20`）+ default →
    `"unknown"`；
  - 枚举 6 值（`NONE=0..CHACHA20=5, COUNT=6`）——**全覆盖**；
- **`aead_mode_name`**（`src/core/aead_core.c`）：
  - 16 cases（`NONE/ECB/CBC/CFB128/OFB/CTR/XTS/CMAC/GCM/CCM/EAX/OCB/
    SIV/GCM_SIV/CHACHA20_POLY1305/XCHACHA20_POLY1305`）+ default →
    `"unknown"`；
  - 枚举 16 值（`NONE=0..XCHACHA20_POLY1305=15, COUNT=16`）——
    **全覆盖**；
- **契约**：default → `"unknown"`（never NULL）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `COUNT` 哨兵走 default 是否符合头文件契约（`aead_cipher_name`
  的 `:364` 契约针对 block_size，未明确 name）；
- 未验证测试对 `"unknown"` 的断言（SP361 已确认覆盖）。
