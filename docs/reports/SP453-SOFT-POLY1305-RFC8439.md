# SP453 — soft Poly1305 (RFC 8439 §2.5.2) 实现审查

## 背景

SP452 候选——soft Poly1305 实现（此前只审了 selftest 向量，未审具体实现）。

## 一、排查结论

- **`aead_p1305_init`**（`src/soft/poly1305_soft.c`）：
  - r[0..4] 按 RFC 7539 clamp（掩码 0x3ffffff/0x3ffff03/0x3ffc0ff/0x3f03fff/0x00fffff）；
  - h[0..4]=0；pad[0..3]=key[16..32] 小端；
- **`aead_p1305_block`**（60 行）：5×5 乘积 d0..d4，26 位分块进位，带 `hibit`（完整块 1<<24，尾部块 0）；
- **`aead_poly1305_soft`**（104 行）：
  - 分 16B 块调用 `aead_p1305_block`（hibit=1<<24）；
  - 尾部块零填充 + `block[n]=1`（1 位填充）+ `hibit=0`；
  - 完全进位 + `h + -p` 常量时间选择（g4 -= 2^26 符号测试，mask 掩码选 h 或 g）；
  - 序列化 w0..w3 + pad 加进位；
- **独立验证**（C 编译，真实编译器）：
  - RFC 8439 §2.5.2 KAT（key `85d6be78..49f51b`，msg `"Cryptographic Forum Research Group"` →
    tag `a8061dc1305136c6c22b8baf0c0127a9`）**OK**；
- **注意**：本轮自测曾出现两次测试-harness 笔误（key 字节 22-23 写成 `6a fd` 而非源码的 `f6 af`；`want[]` 数组 7-15 字节笔误），均已修正并重新通过。实现本身无缺陷；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证多块消息的分块边界（len 非 16 倍数，除 34B 向量外）；
- 未验证常量时间（虽然代码用掩码选 h/g，但需反汇编确认编译器未引入分支）；
- 未验证 `aead_p1305_block` 的 `hibit` 语义在 0 情况（尾部块）。
