# SP388 — `aead_pkcs7_unpad` 的 `len==0` 与 `len<16` 路径审查

## 背景

SP387 同族候选——`aead_pkcs7_unpad` 短缓冲区路径。

## 一、排查结论

- **定义**（`src/modes/aead_stream.c:303-342`）：
  - `out_len == NULL` → `ERR_NULL_PTR`（先于一切）；
  - `*out_len = 0` 后 `buf == NULL` → `ERR_NULL_PTR`；
  - `len == 0` → `ERR_AUTH_FAILED`（**不解引用 buf**）；
  - `len < 16` → 零填充 16 字节块 + `stream_pad_ok(block,16)` +
    `pad > len` 拒绝；`aead_secure_zero(block)` 清零；
  - `len >= 16` → `stream_pad_ok(buf, len)`；
- **9/9 向量正确**（Python 模型）：pad=1/2/3 短块、pad=16 全块、
  pad=0 拒绝、pad 不匹配拒绝、`pad>len` 拒绝、15 零数据 + pad=1；
- **常数时间性**：`len<16` 分支用零填充块使 `stream_pad_ok` 的
  `in_pad` 掩码逻辑与全块一致，**与填充内容无关的分支**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `stream_pad_ok` 在 `pad > 16` 时的行为（`in_pad` 全 0 → diff=0
  → `pad<=16` 拒绝——模型已覆盖）；
- 未验证 `len < 16` 分支的 `memcpy(block + (16-len), buf, len)` 在
  `len=1..15` 的偏移正确性（模型已覆盖）。
