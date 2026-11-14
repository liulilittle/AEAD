# SP441 — `aead_hdr_*`/`aead_ctx_*` 域审查

## 背景

SP440 候选——hdr/ctx 域函数。

## 一、排查结论

- **`aead_hdr_sane`**（`src/core/aead_core.c:385`）：
  - NULL 检查；
  - `kind < AEAD_CTX_KIND_COUNT`（19）；
  - `magic == AEAD_HDR_MAGIC_BASE ^ kind`；
  - `abi == AEAD_ABI_VERSION`；
  - `state <= AEAD_STATE_FINAL`（4）；
- **`aead_hdr_init`**（`src/core/aead_internal.h`）：
  - 写 8 字段：magic/abi/kind/state=READY/flags/cipher/backend/
    rounds/key_len/reserved=0；
  - 与 sane 四重校验一致（magic/abi/kind/state）；
- **`aead_ctx_kind_of`**：sane 包装 → FREE 或 kind；
- **枚举对齐**：ctx kind 19 项（FREE=0..ANY_STREAM=18, COUNT=19）；
  state 5 项（FREE=0..FINAL=4）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_HDR_MAGIC_BASE`/`AEAD_ABI_VERSION` 的具体值（仅确认存在）；
- 未验证 `aead_hdr_init` 的 `reserved=0` 是否被 sane 检查（当前未检查）；
- 未验证 `AEAD_CTX_KIND_FREE` 的 kind=0 与 magic=BASE 的对应。
