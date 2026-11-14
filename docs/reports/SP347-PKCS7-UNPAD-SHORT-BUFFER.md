# SP347 — `aead_pkcs7_unpad` 的 `len < 16` 路径审查

## 背景

SP346 收尾候选——审查 `aead_pkcs7_unpad` 的入口边界（padding oracle 安全关键）。

## 一、排查结论

- **`len < 16` 路径**（`aead_stream.c:317-334`）：
  - `block` 零填充（`memcpy(block + (16 - len), buf, len)`）；
  - `stream_pad_ok(block, 16, &pad)` 检查**整个 16 字节块**的 padding；
  - `ok == 0 || pad > len` → 拒绝（`:329`）；
  - `out_len = len - pad`（`:332`，`pad <= len` 已保证**无下溢**）。
- **Padding oracle 分析**：
  - `len=8, last=2` → 要求 `block[14]=2`（buf 字节，0）→ **拒绝**（正确）；
  - `len=8, last=8` → 要求 `block[8..14]=8`（buf 字节，0）→ **拒绝**（正确）；
  - `len=1..15, last=1` → `out_len = len-1`（**接受**，正确）；
  - **无 oracle 泄露**（检查覆盖全部 padding 字节，分支无关）。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `len == 16` 边界（`stream_pad_ok` 直接调用）；
- 未验证 `len > 16` 且 `pad > len` 的路径（`stream_pad_ok` 的 `pad <= 16` 检查）。
