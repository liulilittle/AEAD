# SP383 — 35+ clear 函数逐类型覆盖核对

## 背景

SP382 未验证项——核对每个非 FREE ctx kind 是否有对应 clear 函数。

## 一、排查结论

- **非 FREE kind**：18 个；
- **clear 函数**：46 个（含 `*_stream_clear`/`*_any_clear` 变体）；
- **覆盖**（按名映射 + 存在性核对）：**18/18 全部有对应 clear 函数**，
  无遗漏；
  - KEY→`aead_key_clear`、SIV_KEY→`aead_siv_key_clear`、
    STREAM→`aead_stream_clear`、XTS→`aead_xts_clear`、
    CMAC→`aead_cmac_clear`、GHASH→`aead_ghash_clear`、
    POLYVAL→`aead_polyval_clear`、CHACHA20→`aead_chacha20_clear`、
    POLY1305→`aead_poly1305_clear`、SHA256→`aead_sha256_clear`、
    HMAC_SHA256→`aead_hmac_sha256_clear`、
    HKDF_SHA256→`aead_hkdf_sha256_expand_clear`、
    GCM/CCM/EAX/OCB/CCP_STREAM→`gcm/ccm/eax/ocb/ccp_clear`、
    ANY_STREAM→`aead_any_stream_clear`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各 clear 函数是否清零**全部**密钥材料字段（仅确认存在）；
- 未验证 `*_stream_clear`/`*_any_clear` 变体与主 clear 的等价性。
