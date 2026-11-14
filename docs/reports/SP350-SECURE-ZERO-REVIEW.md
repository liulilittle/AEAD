# SP350 — `aead_secure_zero` 实现与测试覆盖审查

## 背景

SP349 收尾候选——审查 `aead_secure_zero`（安全关键，防编译器优化消除）。

## 一、排查结论

- **实现**（`src/core/aead_core.c:104-151`）：
  - `volatile uint8_t *p`（防优化消除）；
  - 128 位批量（`__SIZEOF_INT128__`）/ 64 位批量（其他）；
  - 头/尾字节逐一写（**字节粒度**，`len` 精确）；
  - `NULL` 检查（`:108-110`）。
- **测试覆盖**（`tests/soft/test_core_utils.c`）：
  - `core_secure_zero`（`:109-133`）：单长度、部分覆盖（`buf+8, 16`）、
    NULL+0/NULL+n；
  - `core_secure_zero_all_lengths_and_alignments`（`:144-158`）：**全长度
    0..80 × 全对齐 0..17** + **canary**（尾部 31 字节，检测过写）；
- **运行验证**：`ctest -R soft_core` **PASS**（0.01 s）；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证编译器是否真的无法消除 `volatile` 写（需反汇编验证）；
- 未验证 `aead_secure_zero` 在**大长度**（>128 字节）的行为（测试覆盖到 80）。
