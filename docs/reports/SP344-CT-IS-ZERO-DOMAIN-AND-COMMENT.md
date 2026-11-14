# SP344 — `aead_ct_is_zero_u32` 域外行为与注释一致性

## 背景

SP343 收尾候选——审查 `aead_ct_is_zero_u32` 的实现与注释一致性。

## 一、发现

- **域外错误**：`(v-1) >> 31` 对 `v ∈ [2^31, 2^32-1]` 返回 **1**（错误地
  报告非零值为零）；
- **不可达**：3 处调用（`aead_ct_memcmp`、`stream_pad_ok`、`aead_ct_eq_u8`）
  全部传 **字节 OR/XOR**（域 `0..0xFF`）→ `v ≥ 2^31` **不可达**；
- **注释不一致**：原注释「1 when v == 0, else 0」**未声明域限制**。

## 二、修复

`src/core/aead_internal.h:338-346`：注释声明域限制（`v ∈ 0..0x7FFFFFFF`，
即 bit 31 clear），并说明所有调用方的域为 `0..0xFF`。

## 三、验证

- **构建**：零错误零警告；
- **门禁**：21/21 PASS；
- **域分析**：`diff |= (pa[i]^pb[i])`（`aead_core.c:172`）与
  `diff |= (buf^pad) & in_pad`（`aead_stream.c:294`）均为字节 OR → 域 `0..0xFF`。

## 四、未验证

- 未验证 `aead_ct_is_zero_u32` 的**域外输入**是否有未来调用方（当前不可达）；
- 未验证 `aead_ct_eq_u8` 的调用方是否全部传字节。
