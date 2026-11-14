# SP440 — `aead_mode_*` 域审查

## 背景

SP439 候选——mode 域函数。

## 一、排查结论

- **`aead_mode_name`**（`src/core/aead_core.c`）：
  - 16 cases：NONE/ECB/CBC/CFB128/OFB/CTR/XTS/CMAC/GCM/CCM/EAX/OCB/
    SIV/GCM_SIV/CHACHA20_POLY1305/XCHACHA20_POLY1305；
  - default → "unknown"；
- **枚举对齐**（`include/aead/aead_common.h`）：
  - 17 项：NONE=0..XCHACHA20_POLY1305=15, COUNT=16；
  - 16 cases 全覆盖（0 缺失，COUNT 由 default 处理）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_mode_name` 的字符串是否与文档/CLI 一致；
- 未验证 `AEAD_MODE_COUNT` 的 default 路径是否被测试覆盖。
