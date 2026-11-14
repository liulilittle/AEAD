import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-628 check-doc-orphans.py 漏扫 examples/
[症状] `all_text` 扫描 SRC/TESTS/DOCS/BENCH，**不扫 `examples/`** →
     一个**仅在 `examples/` 使用**的宏会被误报为孤儿。
[根因] 与 SP291（`check-doc-macro-usage.py`）同族的扫描范围缺陷。
[判据] ① 须扫描 `examples/`；
     ② 判据：仅在 `examples/` 使用的宏不得被报告为孤儿。
[实测] 真树 0 个此类宏（当前无害），但结构性缺陷。
[同族] D-616（check-doc-macro-usage.py 漏扫 examples/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The examples/ scan blind spot hit a SECOND gate '
    '(`check-doc-orphans.py`).** `all_text` missed `examples/`, so a macro '
    'used only there was reported as an orphan. Add `examples/` to the scan '
    'roots (SP301, D-628).\n'
)
marker = '- **The `\\b`-blocks-`./` defect hit a THIRD gate '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

