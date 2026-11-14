# SP372 — 版本/ABI/能力位审查（aead_version.c）

## 背景

SP371 同族——审查 `aead_version.c` 的 `aead_check_abi`（`:76-88`）、
`aead_size_table_ok`（`:41-74`）与 `aead_features`（`:99-125`）。

## 一、排查结论

- **大小表**：18 个 ctx kind（FREE 除外——无 BYTES 宏，`aead_ctx_bytes(FREE)=0`）
  全部有条目；无遗漏/多余；
- **ABI 检查**：`aead_abi_version() != AEAD_ABI_VERSION` → `ABI_MISMATCH`；
  `sizeof(aead_hdr) != AEAD_HDR_BYTES` → `ABI_MISMATCH`；大小表不符 →
  `ABI_MISMATCH`；
- **能力位**：13 个 `AEAD_FEATURE_*`（12 个无条件设置 + SIMD 条件设置）；
  SIMD 仅当 x86 5 表或 NEON 表任一编译时设置；**0 遗漏**；
- **版本**：`aead_version_number` → `AEAD_VERSION_NUMBER`；
  `aead_abi_version` → `AEAD_ABI_VERSION`（= 1）；
- **测试覆盖**：`tests/api/test_api_core.c:24-28`（`api_check_abi`）、
  `tests/cxx/test_cxx_wrapper.cpp:1010`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_VERSION_NUMBER` 与 `docs/` 声明一致；
- 未验证非 x86 架构下 SIMD 能力位是否正确（需交叉构建）。
