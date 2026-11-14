# SP346 — `aead_internal.h` helper 域/溢出行为审查

## 背景

SP344 同族延伸——审查 `aead_internal.h` 其他 helper 的域限制与溢出行为。

## 一、排查结论

- **`aead_bswap64`**：无条件字节反转（`:176-180` 注释说明 s390x/mips64 教训）；
- **`aead_load_be32/be64`、`aead_store_le32/le64`**：`AEAD_HOST_BIG_ENDIAN`
  条件 swap（正确）；
- **`aead_inc_be32/64`**：`+1` 后 `v == 0u` 检查溢出（正确）；
- **`stream_ctr_inc`（`aead_stream.c:186-195`）**：
  - `low32`：`aead_inc_be32(ctr + 12)`（低 32 位）；
  - 非 `low32`：`aead_inc_be64(ctr + 8)`（高 64 位）溢出时 `aead_inc_be64(ctr)`
    （低 64 位）——**128 位进位逻辑，正确**；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_inc_be64` 在 `ctr + 8` 与 `ctr` 的**重叠**（`ctr` 是 16 字节，
  `ctr + 8` 是后 8 字节，无重叠）；
- 未验证 `stream_ctr_inc` 的 `wrapped` 标志（`stream_ctr_remaining_calc`）。
