# SP360 — `aead_status_str` switch 覆盖完整性审查

## 背景

SP359 同族——审查 `aead_status_str` 的 switch 覆盖（状态码与字符串表一致性）。

## 一、排查结论

- **枚举**（`include/aead/aead_common.h:139-170`）：20 个状态码
  （`AEAD_OK` + `AEAD_ERR_*` -1..-19）；
- **switch**（`src/core/aead_core.c:46-71`）：**20/20 完整覆盖**，
  无遗漏、无多余、无重复，含 `default` → `"unknown status"`；
- **测试覆盖**（`tests/soft/test_core_utils.c:92-106`）：
  - 全枚举遍历（`:92`）；
  - 未知值 `-1000`/`12345` → `"unknown status"`（`:100-101`）；
  - `AEAD_OK` → `"ok"`（`:102`）；
  - `AEAD_ERR_AUTH_FAILED` 不含数字/负号（`:105-106`，防泄露）；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证其他状态码字符串是否含敏感信息（仅抽查 `AUTH_FAILED`）；
- 未验证 `aead_status_str` 的线程安全（返回常量字符串，应安全）。
