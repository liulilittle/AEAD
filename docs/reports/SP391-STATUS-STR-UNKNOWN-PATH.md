# SP391 — `aead_status_str` 未知值路径与 default 分支审查

## 背景

SP390 同族候选——`aead_status_str` 的枚举-开关对应与 default 行为
（SP360 已确认 20/20 覆盖，本轮聚焦 out-of-range）。

## 一、排查结论

- **定义**（`src/core/aead_core.c`）：20 个 `case` + `default: return
  "unknown status"`；
- **枚举**（`include/aead/aead_common.h:140-168`）：`AEAD_OK=0` +
  `AEAD_ERR_INVALID_ARG=-1` .. `AEAD_ERR_AD_COUNT=-19`——**20 个值，
  与 20 个 case 一一对应**；
- **default 路径**：任何 out-of-range 值（如 999、-999）→
  `"unknown status"`——**never NULL**；
- **重复检查**：20 cases 无重复；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_status_str` 在 `aead_status` 为 `int` 强制转换的负数
  边界（如 `-20`）——default 覆盖；
- 未验证测试对 `"unknown status"` 的断言（SP360 已确认覆盖）。
