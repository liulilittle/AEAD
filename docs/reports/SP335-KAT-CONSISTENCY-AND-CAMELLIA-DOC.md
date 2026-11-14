# SP335 — KAT 向量字节一致性验证与 camellia 文档补全

## 背景

SP334 收尾候选——KAT 向量字节一致性（`tests/vectors/kat_*.h` 与
`vectors_index.md` 记录的一致性）。

## 一、验证结果

- **13 个 header 的 COUNT 宏与 `vectors_index.md` 记录全部一致**（编译期
  `sizeof` 计算 vs 文档记录）：`mismatches: 0`；
- **合计 179 一致**（13 个 header 之和）；
- **`kat_camellia.h` 未记录**：实际 `KAT_CAMELLIA_COUNT = 243`，但
  `vectors_index.md` 既无表项也无合计 → **文档缺失**。

## 二、修复内容

1. `tests/vectors/vectors_index.md:27-29`：添加 `kat_camellia.h` 表项
   （243 条，来源 RFC 3713/NTT，独立复核者 `test_camellia.c`）；合计改为
   **422**（179+243）；
2. `tests/vectors/vectors_index.md:4-13`：修正「`gen-kats.py` 重算每一条」
   的声明——补充例外：`kat_camellia.h` 由独立生成器
   `.opencode/tmp/gen_camellia_kat.py` 生成（`gen-kats.py` 不覆盖 Camellia）。

## 三、验证

- **门禁**：18 个文档/代码门禁全部 PASS；
- **C0**：构建零错误零警告。

## 四、未验证

- 未验证 13 个 header 的向量**内容**与生成器的字节一致性（需 `$AEAD_DOCS`
  文档，当前缺失）；
- 未验证 camellia 的 243 条向量内容正确性（由 `test_camellia.c` 遍历）。
