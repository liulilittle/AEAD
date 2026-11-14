import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-660 独立门禁变异敏感性验证
[排查] 7 个独立门禁的变异敏感性。
[结论] 3/3 可变异门禁全部 KILLED（text-encoding 注入 U+FFFD、floor-model
      改 model、digest-ship 改函数名）；check-missing/isa-census 非门禁。
[判据] 独立门禁须真能检测回归（变异 KILLED）；非门禁不应接入门禁集。
[实测] 3/3 KILLED（rc=1→0）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Three independent gates are mutation-sensitive: `check-text-encoding.py` '
    '(inject U+FFFD), `check-floor-model.py` (alter a model floor), '
    '`digest-ship-check.sh` (rename a function) each flip rc=1->0.** '
    '`check-missing.sh` and `isa-kernel-census.py` are audit/report helpers, '
    'not gates, so they must not be wired into a PASS/FAIL set. A gate\'s '
    'classification (gate vs helper) is decided by whether it exits non-zero '
    'on a defect, not by whether it prints PASS (SP333, D-660).\n'
)
marker = '- **25 of 98 `scripts/` files are orphans '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

