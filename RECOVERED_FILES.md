# `.recovered` 文件说明（历史快照档案）

## 清单

| 文件 | 与当前树关系 |
| --- | --- |
| `src/arm/aead_arm_internal.h.recovered` | **更旧快照**（124 行 vs 当前 187 行） |
| `src/arm/sve2_kernels.c.recovered` | **更旧快照**（9474B；ChaCha20 块 250 行 vs 当前 65 行） |
| `tests/arm/cmakelists.txt.recovered` | **历史注册**（含 arm_xts / arm_sve2_chacha20） |
| `docs/reports/ACCEPTANCE.md.recovered-fragment.txt` | 部分片段（268-292 行） |

## 核对结论（2026-11-14）

- `aead_arm_internal.h.recovered` 唯一独有符号 = `aead_chacha20_xor_arm`
  （旧分发入口设计）——当前树已移除，且**刻意不接**（见 SP90 判据：SVE2 ChaCha20
  为标量实现，接分发只会选到更慢路径；见 `src/arm/sve2_kernels.c` 头部注释）。
- `sve2_kernels.c.recovered` 的 ChaCha20 路径同样 **0 条 SVE 指令**（SVE 全在
  `sha256_compress_sve`）——与当前树一致，无未合并的向量化实现。
- `cmakelists.txt.recovered` 注册的两个测试已恢复并评估（见
  `tests/arm/RECOVERED_TESTS.md`）：均未注册（符号缺失 / stub）。

## 使用约定

- 这些文件是**只读历史档案**，不参与构建（未被 CMake 引用）。
- **禁止**将 `.recovered` 内容当作当前树事实；当前树以无后缀文件为准。
- 保留用于审计追溯与防丢；删除属破坏性操作，须显式决定。
