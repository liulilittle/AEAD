# SP424 — `aead_parse_backend` 名称解析审查

## 背景

SP423 候选——后端名称解析表。

## 一、排查结论

- **定义**（`src/core/aead_cpu.c`）：
  - 26 项名称表（13 规范名 + 13 别名）；
  - `aead_name_eq` 比较（大小写不敏感，SP362 已确认）；
  - NULL 检查先于循环；
  - 未匹配 → `ERR_INVALID_ARG`；
- **覆盖**：13/13 后端全覆盖，0 缺失；
  - `SOFT`：`soft`/`c`；
  - `AESNI`：`aesni`/`aes`；
  - `NEON`：`arm-ce`/`arm_ce`/`neon`/`ce`；
  - `RISCV64`：`riscv64`/`rvv`/`riscv`；
  - `PPC64LE`：`ppc64le`/`ppc`/`vsx`；
  - `S390X**：`s390x`/`kvx`；
  - `MIPS64`：`mips64`/`msa`；
  - `LOONGARCH`：`loongarch`/`lsx`/`lasx`；
- **`unknown`**：`backend_name` 的 default 字符串，**非**后端名，
  parse 表不含（正确）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_name_eq` 的大小写不敏感实现（SP362 已确认）；
- 未验证别名表的完整性（是否有遗漏的常用别名）。
