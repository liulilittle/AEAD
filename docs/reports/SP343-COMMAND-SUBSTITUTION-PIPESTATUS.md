# SP343 — 命令替换 `$(... | ...)` 的 `PIPESTATUS` 语义审查

## 背景

SP342 未验证项——命令替换 `$(cmd | tee)` 中 `PIPESTATUS` 的子 shell 语义。

## 一、排查结论

- **58 处** `VAR=$(... | ...)` 赋值（管道在命令替换内）；
- **10 处**测试赋值变量的值（非退出状态）：

| 脚本 | 命令 | 测试 | 正确性 |
|------|------|------|--------|
| `aead-mutation.sh:84` | `find \| head` | `-z` | OK（无匹配→空） |
| `check-doc-snippets.sh:65` | `grep -m1` | `-z` | OK（无匹配→空） |
| `sp5-tls-gate.sh:73` | `comm -23` | `-z` | OK（无差异→空） |
| `test-async-usability.sh:68` | `comm -23` | `-z` | OK |
| `test-tls-asio.sh:59` | `comm -23` | `-z` | OK |
| `tls-legacy-gate.sh:73` | `comm -23` | `-z` | OK |
| `tls1011-interop.sh:87,115` | `grep -oE \| head \| cut` | `-lt` | OK（`${var:-0}` 默认） |
| `verify-scanner-capability.sh:252,303` | `grep -cE` | `-gt` | OK（无匹配→`"0"`） |

- **探针验证**：`grep -c` 无匹配返回 `"0"`（非空）；`grep -oE`/`find`/`comm`
  无匹配返回空；`grep -oE | head -1 | cut` 多匹配取首个正确；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `set -o pipefail` 在命令替换内的传播（多数用 `|| true` 兜底）；
- 未验证 `head -1` 提前关闭导致 `grep` SIGPIPE 的场景（探针显示值正确）。
