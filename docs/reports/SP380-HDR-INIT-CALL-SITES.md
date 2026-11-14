# SP380 — 19 处 `aead_hdr_init` 调用点 kind 一致性核对

## 背景

SP379 未验证项——逐调用点核对 `aead_hdr_init` 的 kind 与上下文类型一致。

## 一、排查结论

- **调用点总计**：19 处（含 2 处多行）；
- **kind 一致性**（逐处核对）：
  - `aead_ccm.c:309` → CCM_STREAM；`aead_ccp.c:449` → CCP_STREAM；
    `aead_eax.c:117` → EAX_STREAM；`aead_gcm.c:399` → GCM_STREAM；
    `aead_ocb.c:266` → OCB_STREAM；
  - `aead_siv.c:939` → SIV_KEY；`aead_key.c:156` → KEY；
  - `aead_chacha20.c:258` → CHACHA20；`aead_poly1305.c:254` → POLY1305；
  - `aead_mac_api.c:274/586/940` → CMAC/GHASH/POLYVAL；
    `:715` → GHASH（多行）；`:1042` → POLYVAL（多行）；
  - `aead_stream.c:916` → STREAM；`aead_xts.c:523` → XTS；
  - `sha256_soft.c:210/414/731` → SHA256/HMAC_SHA256/HKDF_SHA256；
- **19/19 与上下文类型一致**，无错配；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `flags` 参数在各调用点的取值合法性（多数为 0）；
- 未验证 `backend`/`rounds`/`key_len` 参数与实际上下文一致。
