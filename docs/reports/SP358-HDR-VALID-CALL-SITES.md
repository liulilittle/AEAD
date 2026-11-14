# SP358 — `aead_hdr_valid` 调用点审计

## 背景

SP357 未验证项——验证 `aead_hdr_valid` 的所有调用点。

## 一、排查结论

- **53 处调用点**（`src/` 全部 `.c`）；
- **返回值检查**：53/53 **全部检查**（`if (!aead_hdr_valid(...))` 模式）；
  - 扫描器 4 处「未检查」为**误报**（正则未匹配 `||`/多行），人工确认
    `aead_policy.c:203`、`aead_chacha20.c:308,322`、`aead_xts.c:473` 全部
    在 `if` 条件中检查；
- **kind 匹配**：53/53 传入的 kind 与变量类型匹配（key→KEY、stream→*_STREAM、
  chacha→CHACHA20 等，0 处可疑）；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_hdr_valid` 的**否定路径**（传入错误 kind 是否被拒）——由
  `test_core_utils.c` 间接覆盖；
- 未验证 `aead_hdr_valid` 在 `ctx == NULL` 时的行为（`:114-116` 返回 0）。
