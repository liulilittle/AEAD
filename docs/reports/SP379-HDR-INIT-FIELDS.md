# SP379 — `aead_hdr_init` 全字段初始化与 `aead_hdr_valid` 审查

## 背景

SP378 同族——审查 `aead_hdr_init`（`src/core/aead_internal.h:91-106`）与
`aead_hdr_valid`（`:112-121`）。

## 一、排查结论

- **`aead_hdr_init`**：10 个字段全部显式写入（magic = BASE^kind、
  abi = ABI_VERSION、kind、state = READY、flags、cipher、backend、
  rounds、key_len、reserved = 0）；**0 遗漏**；
- **`aead_hdr_valid`**：NULL + magic + abi + kind 三重校验（除 NULL 外）；
- **状态枚举**：FREE(0)/READY(1)/AAD(2)/DATA(3)/FINAL(4)；
- **测试覆盖**：`aead_hdr_valid` 为内部 inline，经 `aead_ctx_kind_of`/
  `hdr_sane` 间接测试（`tests/soft/test_core_utils.c:402-487`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各模式调用点传入 `aead_hdr_init` 的 kind 是否与上下文类型一致
  （需逐调用点核对，共 10 处）；
- 未验证 `flags` 参数在各调用点的取值是否合法。
