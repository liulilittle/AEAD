# SP448 — `aead_memxor`/`aead_partial_overlap`/`aead_tag_equal`/`aead_pkcs7_unpad` 语义审查

## 背景

SP447 候选——memxor/overlap/tag/pkcs7 域。

## 一、排查结论

- **`aead_memxor`**（`src/core/aead_core.c`）：`dst ^= src` 逐字节；
  NULL → 无操作；
- **`aead_partial_overlap`**（`src/aead/aead_common.c`）：
  - NULL/len==0 → 0；a==b → 0（in-place 合法）；
  - a<b → `(b-a)<len`；a>b → `(a-b)<len2`；
  - 7/7 边界向量正确；
- **`aead_tag_equal`**（`src/aead/aead_common.c`）：
  - 返回 `aead_ct_memcmp` → 0 相等 / 1 不等（memcmp 极性）；
  - 常量时间（无长度依赖分支）；
- **`aead_pkcs7_unpad`**（`src/modes/aead_stream.c`）：
  - out_len NULL / buf NULL → `ERR_NULL_PTR`；
  - len==0 → `ERR_AUTH_FAILED`；
  - len<16 → 零填充尾块 + `stream_pad_ok` + `pad<=len`；
  - len>=16 → `stream_pad_ok`；
  - `*out_len = len - pad`；
- **`stream_pad_ok`**：`(i<=pad)` 掩码 + `ct_is_zero` + `pad!=0` +
  `pad<=16`，**无分支**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_pkcs7_unpad` 短缓冲（len<16）的端到端行为（需测试）；
- 未验证 `stream_pad_ok` 的常量时间（掩码实现，需反汇编）；
- 未验证 `aead_partial_overlap` 的 uintptr_t 转换在 32 位平台。
