import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-634 doc_snippets CTest 注册排查（无缺陷）
[排查] `docs/guide/` snippet 引用（8 个）是否全部存在于 `docs/snippets/`（9 个）；
     `doc_snippets` CTest 注册是否传 `--run` 且有 `PASS_REGULAR_EXPRESSION`。
[结论] 全部无缺陷——8 个引用全部存在；`--run` 与 `run=[1-9][0-9]*` 已注册。
[判据] CTest 注册须要求至少运行 1 个 snippet（防降级为仅编译）。
[实测] 17 个门禁全部 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A CTest entry that compiles snippets must also RUN them.** '
    '`doc_snippets` requires `--run` and `PASS_REGULAR_EXPRESSION '
    '"run=[1-9][0-9]*"` so a dropped flag cannot silently degrade the gate to '
    'compile-only (SP307, D-634).\n'
)
marker = '- **Audit the scan scope of every gate against its design target.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

