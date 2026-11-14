# SP429 — `aead_neon_counted_ops` 与 `aead_neon_ops` 槽位对应验证

## 背景

SP427 未验证项——两 NEON 表的槽位一一对应。

## 一、排查结论

- **`aead_neon_ops`**（`src/arm/aes_ce.c:491`）：**22 槽**；
- **`aead_neon_counted_ops`**（`src/core/aead_dispatch.c:489`）：
  **22 槽**；
- **比较**（剥离注释后）：**0 NULL 模式不匹配**、槽数相等；
  - 11 个非 NULL 槽在 counted 表中为 `neon_count_*` 包装；
  - 11 个 NULL 槽在 counted 表中保持 NULL（`des`/`des_ede3`/
    `*_blocks` 系列）；
- **注释干扰**：`aes_ce.c` 的 `aead_neon_ops` 含块注释，直接提取
  会误计为 30 槽——必须剥离注释后计数；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `neon_count_*` 包装函数的签名与原始内核一致（SP418 已确认
  计数调用存在）；
- 未验证 counted 表的 `note_use` 是否覆盖全部 11 个非 NULL 槽。
