# SP404 — `aead_poison_check` 调用方覆盖审查

## 背景

SP403 候选——`aead_poison_check` 的使用状态。

## 一、排查结论

- **定义**（`src/core/aead_api_internal.h:74-77`，`AEAD_INLINE`）：
  `aead_backend_is_poison(backend) ? AEAD_ERR_INTERNAL : AEAD_OK`；
- **调用方**：`src/` **0 处**（仅定义自身）；`tests/` **0 处**；
- **公开性**：`AEAD_INLINE`（internal header），**非公开 API**；
- **同族**：与 SP345 `aead_ct_eq_u8` 同族死代码；
- **结论**：**死代码**（待决：删除或保留）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_INLINE` 是否在某个编译配置下被外部引用（头文件为
  internal，不随库安装）；
- 未验证是否有文档/计划引用该 helper（`docs/` 未扫描）。
