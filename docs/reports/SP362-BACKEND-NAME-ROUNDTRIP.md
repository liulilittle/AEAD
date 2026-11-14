# SP362 — backend 名称往返一致性审查（name ↔ parse）

## 背景

SP361 同族——`aead_backend_name`（枚举→字符串）与 `aead_backend_from_name`
（字符串→枚举，经 `aead_parse_backend`）是一对互逆映射，须验证往返一致性。

## 一、排查结论

- **name 表**（`src/core/aead_core.c:305-323`）：13 个 backend 各一个规范名；
- **parse 表**（`src/core/aead_cpu.c:692-737`）：26 个条目（13 规范名 + 13 别名）；
- **往返一致性**：13/13 **0 失败**——每个 `name(b)` 都能解析回 `b`；
- **别名**：13 个（`aes`→AESNI、`c`→SOFT、`neon`/`ce`/`arm_ce`→NEON、
  `rvv`/`riscv`→RISCV64、`ppc`/`vsx`→PPC64LE、`kvx`→S390X、`msa`→MIPS64、
  `lsx`/`lasx`→LOONGARCH），均为预期；
- **大小写不敏感**：`aead_name_eq`（`src/core/aead_cpu.c:671`）；
- **NULL/未知拒绝**：`name == NULL || out == NULL` → `AEAD_ERR_NULL_PTR`；
  未知名 → `AEAD_ERR_INVALID_ARG`；
- **测试覆盖**（`tests/soft/test_core_utils.c:575-598`）：
  - 全枚举往返（`:575`）；
  - 大小写不敏感（`AESNI`/`Soft`/`ARM-CE`，`:583-587`）；
  - NULL out / 未知名拒绝（`:591-598`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证别名表是否与文档一致（`docs/` 是否声明这些别名）；
- 未验证 `aead_parse_backend` 的线程安全（只读表，应安全）。
