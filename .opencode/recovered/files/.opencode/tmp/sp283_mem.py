import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP283：`check-doc-api-comments.py` 多行声明漏检——`DECL` 用 '
    '`re.match`（行首）+ `[^;{]*`（单行内）→ **只匹配 160 个单行声明**，'
    '**386 个多行声明从未被检查**（与单行名完全不重叠）。修复尝试（已回退）：'
    '`DECL.finditer(text)` + `re.M` → `decl_total: 543`，但家族链回退逻辑'
    '在处理续行时反复出错（134~415 误报），且**暴露 31 个真实未文档化 API**'
    '（`in_docs=False`）。**决策**：回退门禁，下轮专项重设计家族链 + 补 31 个'
    '文档。build/SP283-API-COMMENTS-MULTILINE-MISSED.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP283 — check-doc-api-comments.py 的多行声明漏检（已回退，待下轮修）
**漏检**：`DECL` 用 `re.match`（行首）+ `[^;{]*`（单行内）→ **只匹配 160 个
单行声明**，**386 个多行声明从未被检查**（与单行名完全不重叠）。
**修复尝试（已回退）**：`DECL.finditer(text)` + `re.M` → `decl_total: 543`
（+383），但 `no header comment` 从 29 → 134~415（视回退逻辑而定）——
**家族链回退逻辑**在处理多行声明的续行时反复出错（`j` 定位到续行而非边界）。
**关键发现**：多行声明检查**暴露了 31 个真实未文档化 API**
（`in_docs=False`：`aead_eax_stream_init`、`aead_ocb_stream_init`、
`aead_dsa_priv_from_pem` 等）——这些 API 确实**无头文件注释且无文档**。
**决策**：回退门禁至原状，把 31 个未文档化 API 记入 discover.md，**下轮专项**：
① 重设计家族链回退逻辑（用 `DECL.finditer` 的 `start`/`end` 精确定位）；
② 补 31 个 API 的头文件注释 + 文档。
**C0**：无 C 代码改动（门禁回退）；门禁真树 PASS（原状）；17 个门禁全部 PASS。
报告 `build/SP283-API-COMMENTS-MULTILINE-MISSED.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

