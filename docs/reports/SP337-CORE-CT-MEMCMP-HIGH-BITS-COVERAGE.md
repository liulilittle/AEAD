# SP337 — `core_ct_memcmp_high_bits` 覆盖审查

## 背景

SP336 收尾候选——审查 SP311 新增的 `core_ct_memcmp_high_bits` 测试覆盖。

## 一、排查结论

- **测试覆盖**：`test_core_utils.c:218-246` 遍历 32 位（bit 0..31），每字节
  单 bit 差异 + 全 0xFF + 相等 → 覆盖完整；
- **`diff` 域**：`aead_core.c:172` 的 `diff |= (pa[i]^pb[i])` 每项 ≤ 0xFF，
  **OR 不可能超过 0xFF** → `>> 31` 与 `>> 30` 在 `diff ∈ 0..0xFF` 域**完全
  等价**（SP311 已证）；
- **多字节累积盲区**：不存在——`diff` 的域上界为 0xFF，多字节 OR 不会扩大域；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_ct_is_zero_u32` 的**非字节域**输入（仅字节 OR 可达）；
- 未验证 `aead_ct_memcmp` 的 `len` 边界（0/1/NULL/重叠）。
