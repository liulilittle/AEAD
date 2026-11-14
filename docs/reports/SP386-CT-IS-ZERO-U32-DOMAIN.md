# SP386 — `aead_ct_is_zero_u32` 定义与全部调用方域确认

## 背景

SP385 未验证项——定位 `aead_ct_is_zero_u32` 定义，确认全部调用方传入
值在 0..0xFF 域内（函数 `(v-1)>>31` 仅对该域正确）。

## 一、排查结论

- **定义**（`src/core/aead_internal.h`）：`return ((v - 1u) >> 31) & 1u;`
  —— `v==0` 时 `0xFFFFFFFF>>31=1`；`v≥1` 时 `0`；
- **全域扫描**（Python 模型 0..255）：**0 违规**——`v==0`→1，`v≥1`→0；
  域外 `v≥2^31` 返回 1（极性偶然正确，但域外无调用）；
- **调用方**（4 处，2 处外部）：
  - `src/core/aead_core.c:174`：`diff |= (uint32_t)(pa[i]^pb[i])`——
    字节 XOR OR，域 **0..0xFF**（in-domain）；
  - `src/modes/aead_stream.c:296`：`diff |= (uint32_t)(buf[..]^pad) & in_pad`
    ——字节 XOR & 掩码 OR，域 **0..0xFF**（in-domain）；
- **PKCS#7 逻辑**（`aead_stream.c:291-298`）：`ok = is_zero(diff) &
  pad!=0 & pad<=16`；`in_pad` 掩码精确选择 `i<=pad` 位置——正确；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_stream.c` 的 `buf[len-i]` 索引在 `len < pad` 时的行为
  （`pad` 来自 `buf[len-1]`，`len>=16` 由调用方保证——SP347/348 已确认）；
- 未验证其他架构/编译器下 `>> 31` 的符号右移语义（`uint32_t` 无符号，逻辑右移）。
