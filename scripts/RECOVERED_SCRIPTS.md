# scripts/ 恢复脚本说明（2026-11-14）

## 背景

opencode.db 记录了 26 份 `scripts/` 的 write 操作，树中仅存 2 份。本轮从 db
恢复 24 份缺失脚本（见 `docs/reports/README.md` 同批恢复）。

## 恢复清单（24 份）

| 脚本 | 与当前树兼容性 |
| --- | --- |
| `check-doc-api-comments.py` | FAIL（历史快照） |
| `check-doc-args.py` | FAIL（依赖 README.md，当前树无） |
| `check-doc-commands.py` | FAIL（同上） |
| `check-doc-enum-comments.py` | PASS |
| `check-doc-enums.py` | FAIL（1 处 en/zh 不对称） |
| `check-doc-field-comments.py` | PASS |
| `check-doc-gates.sh` | 入口（聚合上述子门禁） |
| `check-doc-macro-usage.py` | PASS |
| `check-doc-macro-values.py` | PASS |
| `check-doc-orphans.py` | FAIL（1 新 orphan） |
| `check-doc-pair-consistency.sh` | **内容为 Python**（文件名 .sh 历史遗留） |
| `check-doc-signatures.py` | FAIL（签名漂移） |
| `check-doc-structs.py` | PASS |
| `check-doc-typedefs.py` | PASS |
| `check-doc-values.py` | FAIL（依赖 README.md） |
| `check-header-self-containment.sh` | PASS |
| `check-internal-comments.py` | FAIL（9 内部函数无注释） |
| `check-macro-shifts.py` | PASS |
| `check-tree-coverage.sh` | FAIL（LastTest.log 未生成，环境态） |
| `docgate_common.py` | 公共模块 |
| `gen_legacy_oracle.py` | 生成器 |
| `gen_sp5_tls_vectors.py` | 生成器 |
| `gen_tls10_vectors.py` | 生成器 |
| `qemu-cross-suite.sh` | 交叉套件 |

## 重要约定

- 这些脚本是**历史快照**（产出时刻的状态），**未接入 ctest**（无 `add_test` 注册），
  也**不在** `docs/build/VERIFICATION_BUILD.md` 的脚本清单中。
- **禁止**将 FAIL 结果当作当前树缺陷：脚本与当前树已漂移（README.md 缺失、
  签名演进入库、内部注释规范变化）。
- 当前树的 doc 门禁以 `scripts/check-doc-snippets.sh`（PASS）与 ctest 为准。
- 本目录脚本仅作**防丢档案**；如需启用某门禁，须先与当前树对齐并重新验证。
