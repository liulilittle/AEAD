# SP308 — 功能性验证（C 代码构建 + ctest + 变异测试）

## 背景

SP306/SP307 连续 2 轮排查无缺陷，门禁脚本的**重复知识**与**扫描范围**
问题已穷尽，转向**功能性验证**（C 代码构建、ctest 全量、变异测试）。

## 一、验证结论

- **构建**：`cmake --build build/wsl-release-native` rc=0（零错误零警告）；
- **ctest**：**124/124 全过**（rc=0）；
- **变异测试**：改坏 `aead_ct_is_zero_u32`（`src/core/aead_internal.h`）→
  编译门拦截（`-Werror`，未使用 `v`）→ **KILLED**；恢复后 124/124 全过。

## 二、变异测试细节

| 变异 | 被测实现 | 结果 |
|---|---|---|
| A：`aead_ct_is_zero_u32` 返回 0（保留 `v` 使用） | `src/core/aead_internal.h:30` | **KILLED**（编译门） |
| 还原后 | — | 124/124 全过 |

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证变异体是否在**其他构建配置**（如 `build/wsl-release-native` 之外）
  也被拦截；
- 未验证 `test_constant_time`（D-492）是否在本次 ctest 中偶发 FAIL
  （本次 124/124 全过，但 D-492 为偶发）。
