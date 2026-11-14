import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-665 将 3 个变异敏感门禁接入 check-doc-gates.sh
[排查] SP333 验证的 3 个变异敏感门禁未接入门禁集。
[修复] `check-doc-gates.sh` 的 `GATES` 新增 3 项（17→21 门禁）。
[验证] 21/21 PASS；3/3 变异 KILLED；恢复后 21/21 PASS；ctest rc=0。
[判据] 变异敏感门禁须接入门禁集；接入后须验证变异仍可检测。
[实测] 3/3 KILLED；21/21 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`check-doc-gates.sh` now runs 21 gates: the original 17 plus '
    '`check-text-encoding.py`, `check-floor-model.py`, `digest-ship-check.sh` '
    'and `check_kat_coverage.sh`.** All three additions were mutation-verified '
    'before wiring (SP333), so their presence in the gate set is load-bearing. '
    'A gate set that grows by unverified scripts is a list, not a gate (SP338, '
    'D-665).\n'
)
marker = '- **Three independent gates are mutation-sensitive: '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

