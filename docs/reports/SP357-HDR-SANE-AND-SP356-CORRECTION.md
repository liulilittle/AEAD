# SP357 — `aead_hdr_sane` magic 与 kind 绑定验证 + SP356 结论纠正

## 背景

SP356 收尾时发现结论矛盾：SP356 判定 `aead_ctx_state` 死代码，但 `test_core_utils.c` 有命中。本轮复核并纠正。

## 一、SP356 结论纠正

**原结论（错误）**：`aead_ctx_state` 无调用方（死代码）；`aead_ctx_kind_of` 无直接测试。

**实际（正确）**：
- `aead_ctx_state`：**6 处测试调用**（`tests/soft/test_core_utils.c:403,409,459,464,488`、
  `tests/modes/test_modes.c:1610`）；
- `aead_ctx_kind_of`：**6 处测试调用**（`:402,408,458,467,470,487`）+ `aead.hpp` 7 处 + `aead_key_sane`；
- **根因**：原 grep 命令拼写失误（静默失败被误读为「无匹配」）。

## 二、SP357 验证：magic 与 kind 绑定

- **初始化**（`aead_internal.h:96-97`）：`magic = AEAD_HDR_MAGIC_BASE ^ kind`，
  `abi = AEAD_ABI_VERSION`；
- **自洽校验**（`aead_core.c:393-402` `aead_hdr_sane`）：用**头中 kind** 计算
  magic（`BASE ^ h->kind`）→ 防伪造 kind 字段；
- **类型校验**（`aead_internal.h:112-121` `aead_hdr_valid`）：用**调用方 kind**
  计算 magic → 防错型指针；
- **四重检查**：kind 范围 + magic + abi + state 范围；
- **结论**：**无缺陷**。

## 三、C0

构建零错误零警告；ctest rc=0。

## 四、未验证

- 未验证 `AEAD_HDR_MAGIC_BASE`（`0x41454144` = "AEAD"）与 kind 的碰撞概率
  （kind ≤ 19，异或空间足够）；
- 未验证 `aead_hdr_valid` 的所有调用点。
