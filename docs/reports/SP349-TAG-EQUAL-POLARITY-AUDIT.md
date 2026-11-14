# SP349 — `aead_tag_equal` 调用方极性审查

## 背景

SP348 收尾候选——审查 `aead_tag_equal` 所有调用方的极性约定（SP315 验证了
契约，本轮检查调用方）。

## 一、排查结论

- **契约**（`aead_common.c:29-34`）：`aead_ct_memcmp` 极性——**0 = 相等**，
  1 = 不同；对称（异或）；
- **9 处调用方全部 `!= 0` 拒绝**：

| 脚本 | 行 | 拒绝条件 |
|------|----|----------|
| `aead_aegis.c` | 1210-1213 | `bad != 0` |
| `aead_ascon.c` | 394 | `!= 0` |
| `aead_ccm.c` | 590-593 | `bad != 0` |
| `aead_ccp.c` | 688 | `!= 0` |
| `aead_eax.c` | 425-428 | `bad != 0` |
| `aead_gcm.c` | 797-799 | `diff != 0` |
| `aead_gcm_siv.c` | 663 | `bad`（后续检查） |
| `aead_ocb.c` | 856-859 | `bad != 0` |
| `aead_siv.c` | 711 | `bad`（后续检查） |

- **参数顺序**：对称，无关；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_gcm_siv.c:663`/`aead_siv.c:711` 的 `bad` 后续使用（已确认
  后续有 `bad != 0` 检查）；
- 未验证 `aead_tag_equal` 的 `len` 边界（0/1/NULL）。
