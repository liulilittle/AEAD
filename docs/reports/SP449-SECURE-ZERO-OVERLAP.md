# SP449 — `aead_secure_zero`/`aead_ranges_overlap` 语义审查

## 背景

SP448 候选——secure_zero/overlap 域。

## 一、排查结论

- **`aead_secure_zero`**（`src/core/aead_core.c`）：
  - NULL → 无操作；
  - 三路径：`volatile` 128位字（`__SIZEOF_INT128__`）/`volatile` 64位字/`volatile` 字节；
  - 每路径先处理未对齐头部，再按字清零，最后尾部字节；
  - 全程 `volatile`，禁止编译器优化掉；
- **`aead_ranges_overlap`**（`src/core/aead_core.c`）：
  - NULL/len==0/len2==0 → 0；
  - `a==b` → 返回 `0<len`，即 len>0 时返回 1（视为重叠）；
  - 与 `aead_partial_overlap`（`a==b` → 0，允许就地）**语义矛盾**；
- **`aead_ranges_overlap` 无任何调用方** → **死代码**；
- **`aead_wipe128_t`/`aead_block_api` 不存在**（连名字都没有，前序引用为误记）；
- **调用方**：`aead_partial_overlap` 被 aead_aegis/aead_ascon/aead_common/aead_siv 5 处调用；
- **结论**：`aead_secure_zero` 无缺陷；`aead_ranges_overlap` 与 `partial_overlap` 语义矛盾且为死代码。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `volatile` 128位清零在 MSVC/无 `__SIZEOF_INT128__` 平台的退化；
- 未验证 `ranges_overlap` 删除后的影响（无调用方，应安全）；
- `aead_partial_overlap` 允许就地（a==b → 0）的设计意图未确认。
