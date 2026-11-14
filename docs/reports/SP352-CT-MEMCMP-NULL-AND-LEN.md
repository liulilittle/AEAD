# SP352 — `aead_ct_memcmp` 的 NULL 处理与长度边界审查

## 背景

SP349 未验证项——审查 `aead_ct_memcmp` 的 NULL 处理与长度边界。

## 一、排查结论

- **实现**（`src/core/aead_core.c:158-175`）：
  - `len == 0` → 返回 0（**先于 NULL 检查**，`:165-167`）；
  - `len > 0` 且任一 NULL → 返回 1（**不解引用**，`:168-170`）；
  - 循环 `diff |= (pa[i]^pb[i])`（**无条件**，仅依赖 `len`）。
- **时序安全**：`len` 是**公开参数**（tag 长度），分支顺序（`len==0` 先于
  NULL）**不泄露**秘密数据；循环次数仅依赖 `len`。
- **测试覆盖**（`tests/soft/test_core_utils.c:179-204`）：
  - 极性（0=相等）；首/尾/任意字节差异；`len==0`/`NULL+0`/`NULL+>0`；
    单字节高位差异；
- **运行验证**：`ctest -R soft_core` **PASS**（0.01 s）。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_ct_memcmp` 的**重叠**缓冲（`a == b` 应返回 0）；
- 未验证 `aead_tag_equal` 传递 NULL 的行为（由 `aead_ct_memcmp` 处理）。
