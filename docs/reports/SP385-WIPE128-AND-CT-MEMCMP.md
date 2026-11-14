# SP385 — `aead_wipe128_t` 定义与 `ct_memcmp`/`tag_equal` 常数时间性审查

## 背景

SP384 同族——定位 `aead_wipe128_t` 定义，审查 `aead_ct_memcmp`
（`src/core/aead_core.c:153-`）与 `aead_tag_equal`（`src/aead/aead_common.c:29-34`）。

## 一、排查结论

- **`aead_wipe128_t`**：`__extension__ typedef unsigned __int128`——
  128 位无符号整型，用于 16 字节批量清零；
- **`aead_ct_memcmp`**：
  - `len == 0` → 0（先于 NULL 检查，不解引用）；
  - `pa == NULL || pb == NULL` → 1（不等）；
  - 循环 `len` 次**无条件**（无提前 break），`diff |= pa[i] ^ pb[i]`；
  - 返回 `1u - aead_ct_is_zero_u32(diff)`（memcmp 极性：0=相等）；
- **`aead_ct_is_zero_u32` 边界**（Python 模型）：`diff=0`→`is_zero=1`→
  返回 0；`diff=1..0xFF`→`is_zero=0`→返回 1——**7/7 向量正确**；
- **`aead_tag_equal`**：直接委托 `aead_ct_memcmp`（同极性、同长度时间）；
- **测试覆盖**：`tests/soft/test_core_utils.c` 常数时间测试矩阵；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ct_is_zero_u32` 在 `diff ≥ 2^31` 时的域外行为（SP344 已
  确认调用方全传字节 OR，域 0..0xFF）；
- 未验证 `aead_tag_equal` 的全部 9 处调用方极性（SP349 已确认 `!= 0` 拒绝）。
