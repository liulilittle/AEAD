import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-661 修复 vectors_index.md 的 /tmp 路径违规
[排查] `gen-kats.py` 依赖的 `$AEAD_DOCS` 文档路径；`vectors_index.md:32`。
[修复] 正文与代码块改为 `$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录）。
[验证] `grep` 确认无 `/tmp/aead-docs` 残留；18 门禁 PASS；构建零错误零警告。
[判据] 文档中的临时目录路径须遵守 AGENTS.md 硬约束（禁止系统 TEMP）。
[实测] 修复后无 `/tmp` 违规。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`vectors_index.md` documented `/tmp/aead-docs/` while `gen-kats.py` '
    'defaults to `$ROOT/.opencode/tmp/aead-docs` — a stale path that also '
    'violates the no-system-TEMP rule.** Doc and code disagreed; both now '
    'name the in-repo dir. When auditing a generator\'s inputs, check the '
    'documented fetch path against the script\'s default (SP334, D-661).\n'
)
marker = '- **Three independent gates are mutation-sensitive: '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

