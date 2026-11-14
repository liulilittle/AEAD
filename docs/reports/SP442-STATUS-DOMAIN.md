# SP442 — `aead_status_str` 域审查

## 背景

SP441 候选——status 域函数。

## 一、排查结论

- **`aead_status_str`**（`src/core/aead_core.c:46`）：
  - 20 cases：OK + ERR_INVALID_ARG/NULL_PTR/BUFFER_TOO_SMALL/STATE/
    OVERLAP/NOT_SUPPORTED/BACKEND_UNAVAILABLE/KEY_LEN/NONCE_LEN/
    TAG_LEN/LENGTH_LIMIT/INCOMPLETE_BLOCK/DATA_UNIT_LEN/
    COUNTER_EXHAUSTED/AUTH_FAILED/INTERNAL/CTX_CORRUPT/ABI_MISMATCH/
    AD_COUNT；
  - default → "unknown status"；
- **枚举对齐**（`include/aead/aead_common.h:139-170`）：
  - 20 项：OK=0, ERR -1..-19；
  - 20 cases 全覆盖（0 缺失）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证字符串与文档/CLI 一致性；
- 未验证 `AEAD_ERR_AD_COUNT` 的 SIV 126 上限语义。
