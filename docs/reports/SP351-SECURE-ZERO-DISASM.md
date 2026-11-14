# SP351 — 反汇编验证 `aead_secure_zero` 的 volatile 写

## 背景

SP350 未验证项——反汇编验证 `volatile` 写未被 `-O3` 优化消除。

## 一、验证结果

- **对象**：`build/wsl-release-native/.../aead_core.c.o`（`-O3`）；
- **反汇编**：`aead_secure_zero` 函数体 201 行；
- **写指令**：
  - **16 处 `movb $0x0`**（头 1 + 尾 15，逐字节覆盖偏移 `0x0..0xd`）；
  - **3 处 `movaps %xmm0`**（16 位批量，`pxor` 零）；
  - **9 处 `pxor`**（零向量）；
- **结论**：`volatile` 写**全部保留**（`-O3` 未消除），字节粒度精确。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证其他编译器（clang/MSVC）的反汇编；
- 未验证其他构建类型（Debug/ASan）。
