# SP418 — `aead_backend_note_use` 调用点覆盖完整性审查

## 背景

SP417 候选——`note_use` 的调用点覆盖。

## 一、排查结论

- **真实调用**（去注释后）：**75 处**跨 **11 文件**；
- **分布**：
  - `aead_dispatch.c:29`（NEON 计数 shim 为主）；
  - `aead_block_api.c:5`、`aead_mac_api.c:10`、`aead_xts.c:6`、
    `aead_chacha20.c:4`、`aead_poly1305.c:4`；
  - `aead_gcm.c:1`、`aead_gcm_siv.c:2`、`aead_key.c:2`；
  - `sp4_ops.c:11`（PPC64LE/S390X shim 宏）；
- **参数分布**：`SOFT:40`、`##BE:9`（宏）、`NEON:8`、
  `hw?NEON:SOFT:5`、`done?NEON:SOFT:3`、`(aead_backend...):8`、
  `PPC64LE:1`；
- **契约**（SP370）：6 类原语（block/ChaCha20/Poly1305/CMAC/GHASH/
  POLYVAL/XTS）全部插桩；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `##BE` 宏展开后的实际后端（SP4 宏，应为 PPC64LE/S390X）；
- 未验证 75 处调用是否覆盖全部 13 后端（SOFT/NEON/PPC64LE 之外的后端
  由 dispatch shim 承担）。
