import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-659 孤儿门禁扫描
[排查] 98 个 `scripts/` 脚本中未被任何脚本引用的孤儿。
[结论] 25 个孤儿脚本；7 个独立门禁全部可执行且 PASS
      （text-encoding/missing/floor-model/digest-ship/tls1011/
      tls12-psk/isa-census）；但**未接入门禁集**（与 SP330 同型）。
[判据] 独立门禁须接入门禁集；孤儿须分类（门禁/生成器/辅助）。
[实测] 7/7 独立门禁 rc=0。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **25 of 98 `scripts/` files are orphans (referenced by no script); '
    '7 are independent gates that all pass but are wired into no gate set.** '
    '`check-text-encoding.py`, `check-missing.sh`, `check-floor-model.py`, '
    '`digest-ship-check.sh`, `tls1011-interop.sh`, `tls12-psk-interop.sh` '
    'and the two ISA census scripts each exit 0 today, but nothing runs them '
    'automatically, so their regressions are unguarded. Sweep for orphans by '
    'stem-matching every script against the concatenated text of all scripts '
    '(SP332, D-659).\n'
)
marker = '- **`check_kat_coverage.sh` now distinguishes verify_kats targets from '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

