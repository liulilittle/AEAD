# SP249 — 一致性门禁扩展到 docs/ 顶层文档

## 背景

SP248 收尾候选：把 `docs/*.md`（非 `docs/api/`）与 `README.*.md` 纳入一致性门禁。

## 一、清点结果

| 位置 | en/zh 对数 | 说明 |
|---|---|---|
| `docs/api/` | 34 | SP248 已覆盖 |
| `docs/`（顶层） | **1** | `README.en.md` ↔ `README.zh.md` |
| 仓库根 | 0 | 只有 `README.md`（无 en/zh 对） |

`docs/` 顶层另有 4 个**无 en/zh 对**的文档：
`PORTABILITY.md`、`build.md`、`perf-floor-gate.md`、`performance.md`。
它们**不是**翻译对，门禁不适用（无对照物）。

**结论**：扩展只需覆盖 `docs/` 一个目录，新增 1 对，
该对代码块**零差异**（35 对全 PASS）。

## 二、门禁改动

```python
dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs')]
```

- 白名单键从 `aead_tls_handshake` 改为 `docs/api/aead_tls_handshake`
  （相对 ROOT 的路径，避免跨目录重名冲突）。
- 结果：`RESULT: PASS -- 35 en/zh pairs have identical code blocks`。

## 三、自测扩展

新增第 4 个夹具：`docs/README.en.md` ↔ `docs/README.zh.md` 植入代码漂移
（`demo_one` vs `demo_two`），断言门禁 rc=1 且点名 `README`。

**修正**：`os.makedirs(docs)` 在夹具已存在时抛 `FileExistsError`，
改 `exist_ok=True`。

## 四、变异测试

| 变异 | 结果 |
|---|---|
| 删除 `docs/` 目录（回到只扫 `docs/api`） | **KILLED**：selftest rc=1，`docs/ pair drift must fail` |
| 还原后 | selftest rc=0 |

## 五、一次"看似成功"的失败

扩展后首次运行门禁报
`FAIL api/aead_tls_handshake block 1` ——
因为白名单键是 `aead_tls_handshake`，而新代码生成的键是
`api/aead_tls_handshake`（`os.path.basename(D)`）。
**修正**：改用 `os.path.relpath(D, ROOT)`，键变为 `docs/api/...`，
白名单同步更新。若只看"门禁 PASS/FAIL"而不核对**键名**，
这类"白名单失效"会被误判为漂移。

## 未验证

- `docs/` 顶层 4 个无对照文档是否需要**单独的**一致性检查
  （如 `build.md` 与 `README` 之间的构建命令是否一致）——本轮未做。
- 根 `README.md` 与 `docs/README.zh.md` 是否内容重复、是否应互为对照——未做。
- 门禁只比代码块，**行内代码**（single-backtick）与**表格**未纳入。
