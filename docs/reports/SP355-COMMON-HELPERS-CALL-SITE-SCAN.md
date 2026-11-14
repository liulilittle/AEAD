# SP355 — `aead_common.h` 公开 helper 调用点与契约扫描

## 背景

SP354 收尾候选——扫描 `aead_common.h` 其他公开 helper 的调用点与契约一致性。

## 一、排查结论

- **20 个 `AEAD_API` helper**（`aead_common.h`）**全部有调用点**
  （`src/`/`tests/`/`bench/`）；
- **调用点最少**：`aead_ctx_align`（4 处：1 定义 + 3 测试）；
- **`aead_ctx_align`/`aead_ctx_bytes`**：未知/FREE kind → 0，其他 → 64/表值
  （契约正确，`aead_core.c:358-377`）；
- **测试覆盖**：`test_core_utils.c:450-454`（有效 kind/ FREE / 未知 200）；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证**外部**调用方（公开 API）；
- 未验证 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。
