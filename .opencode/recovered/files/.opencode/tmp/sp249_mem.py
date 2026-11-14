import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP249：一致性门禁扩展到 `docs/` 顶层——清点：`docs/api/` 34 对 + '
    '`docs/` **1 对**（`README.en.md` ↔ `README.zh.md`）+ 根 0 对 = **35 对全 PASS**，'
    '新覆盖对零差异。`docs/` 另 4 个文档（PORTABILITY/build/perf-floor-gate/performance）'
    '无 en/zh 对照，不适用。门禁 `dirs` 增 `docs`，白名单键改相对 ROOT 路径'
    '（`docs/api/aead_tls_handshake`）。**一次"看似成功"的失败**：扩展后白名单键失配'
    '（`aead_tls_handshake` vs `api/aead_tls_handshake`），报假漂移——'
    '改用 `os.path.relpath(D, ROOT)` 修正。'
    '自测新增第 4 夹具（`docs/` 对漂移）；变异（删 `docs/` 目录）**KILLED**。'
    'build/SP249-DOC-PAIR-EXTENSION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP249 — 一致性门禁扩展到 docs/ 顶层
**清点**：`docs/api/` 34 对 + `docs/` 1 对（`README.en.md` ↔ `README.zh.md`）
+ 根 0 对 = **35 对**。`docs/` 另 4 个文档（PORTABILITY / build /
perf-floor-gate / performance）无 en/zh 对照，门禁不适用。
**改动**：门禁 `dirs` 增 `docs`；白名单键改相对 ROOT 路径
（`docs/api/aead_tls_handshake`）。结果 `PASS -- 35 pairs`。
**一次"看似成功"的失败**：扩展后白名单键失配——新代码用
`os.path.basename(D)` 生成 `api/aead_tls_handshake`，而白名单是
`aead_tls_handshake`，门禁报 `FAIL api/aead_tls_handshake block 1`（假漂移）。
改用 `os.path.relpath(D, ROOT)` 后键为 `docs/api/...`，白名单同步更新。
**自测**：新增第 4 夹具（`docs/README.*.md` 植入 `demo_one` vs `demo_two` 漂移），
断言 rc=1 且点名 `README`；`os.makedirs` 改 `exist_ok=True`。
**变异 KILLED**：删除 `docs/` 目录 → selftest rc=1（`docs/ pair drift must fail`）。
报告 `build/SP249-DOC-PAIR-EXTENSION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

