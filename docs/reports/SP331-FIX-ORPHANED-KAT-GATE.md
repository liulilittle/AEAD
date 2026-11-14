# SP331 — 修复 `check_kat_coverage.sh` 孤儿门禁

## 背景

SP330 发现 `check_kat_coverage.sh` 两个缺陷：(1) 阶段 1 误报 `kat_camellia.h`
未被 `verify_kats.c` 包含；(2) 该脚本**未接入**任何门禁集。

## 一、修复内容

### 1. 修正误报（阶段 1 重写）

原逻辑：所有 `kat_*.h` 必须被 `verify_kats.c` 包含 → camellia 误报。

新逻辑：每个 `kat_*.h` 必须满足其一：
- (a) 被 `verify_kats.c` 包含**且**遍历；
- (b) 被某个测试文件（`tests/**/*.c`）包含**且**遍历其 `*_COUNT`。

camellia 由 `tests/soft/test_camellia.c:57-62` 遍历 → `ok`。

### 2. 接入门禁集

`scripts/check-doc-gates.sh` 的 `GATES` 数组新增
`../tests/oracle/check_kat_coverage.sh` → 18 个门禁。

## 二、验证

- **变异测试**：删除 `test_camellia.c` 的 KAT 循环（`i < KAT_CAMELLIA_COUNT`
  → `i < 0u`）→ 门禁 **rc=1 FAIL**；恢复后 **rc=0 OK**。**KILLED**。
- **门禁集**：18 个门禁全部 PASS（`check_kat_coverage.sh` 输出
  `headers iterated by verify_kats.c: 13`、`headers covered by other tests: 1`、
  `COVERAGE OK`）。
- **C0**：构建零错误零警告；ctest rc=0（124 测试，1 跳过）。

## 三、未验证

- 未验证其他 KAT header 的遍历（仅 camellia 有独立测试）；
- 未验证 `verify_kats` 的完整运行（依赖 OpenSSL oracle）。
