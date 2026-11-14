import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP307：`doc_snippets` CTest 注册与 snippet 引用排查——`docs/guide/` 引用\n'
    '  8 个 snippet 全部存在（9 个）；`doc_snippets` 已注册 `--run` +\n'
    '  `PASS_REGULAR_EXPRESSION "run=[1-9][0-9]*"`；glob 覆盖全部 9 个。\n'
    '  **本轮无缺陷**。build/SP307-SNIPPET-REFERENCE-AUDIT-NO-DEFECT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP307 — doc_snippets CTest 注册与 snippet 引用排查（无缺陷）
**排查**：SP306 候选——`check-doc-snippets.sh` 的 `doc_snippets` CTest 注册
是否覆盖 `docs/guide/` 中的 snippet 引用。
**结论**：全部**无缺陷**——`docs/guide/` 引用 8 个 snippet 全部存在（9 个）；
`doc_snippets` 已注册 `--run` + `PASS_REGULAR_EXPRESSION "run=[1-9][0-9]*"`；
glob 覆盖全部 9 个。
**C0**：无代码改动；17 个门禁全部 PASS。
报告 `build/SP307-SNIPPET-REFERENCE-AUDIT-NO-DEFECT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

