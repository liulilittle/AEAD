# SP370 — `aead_backend_note_use` 调用点覆盖审查

## 背景

SP369 同族——验证 `aead_backend_hooks.c` SCOPE 注释宣称的 Phase 5 原语
（block、ChaCha20、Poly1305、CMAC/GHASH/POLYVAL、XTS）是否全部插桩。

## 一、排查结论

- **调用点总计**：78 处（`src/` 内，含 1 处定义 + 1 处宏定义）；
- **SCOPE 覆盖**（逐原语核对）：
  - block：`aead_block_api.c` 5 处 + `aead_dispatch.c` 29 处（x86/ARM shim）；
  - ChaCha20：`aead_chacha20.c` 4 处（1 处 latch + 3 处 soft 回退）；
  - Poly1305：`aead_poly1305.c` 4 处；
  - CMAC/GHASH/POLYVAL：`aead_mac_api.c` 12 处；
  - XTS：`aead_xts.c` 6 处（3 处 latch + 3 处 soft 回退）；
  - 其他：`aead_gcm.c` 1 处、`aead_gcm_siv.c` 2 处、`aead_key.c` 2 处、
    `sp4/sp4_ops.c` 12 处（宏展开）；
- **插桩模式**：加速路径记 latch backend（`(aead_backend)h->backend` 或
  三元 `hw ? NEON : SOFT`）；soft 回退路径记 `AEAD_BACKEND_SOFT`——与
  `aead_backend_use_counts` 语义（跟随执行内核而非 latch）一致；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `sp4_ops.c` 宏展开的实际插桩数量（需交叉构建）；
- 未验证计数器的「内核执行」语义是否与文档完全一致（需端到端测试）。
