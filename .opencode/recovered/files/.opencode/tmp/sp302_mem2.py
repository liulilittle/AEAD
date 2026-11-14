import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-629 check-doc-orphans.py 白名单重复知识
[症状] `KNOWN` 硬编码 10 个宏名，与 `check-doc-macro-usage.py` 的 `WHITELIST`
     （带理由字典）**重复知识**（C4-C6），两处独立维护。
[根因] 白名单在两处独立定义。
[判据] ① 单一事实源；
     ② 判据：新增/删除 justified 宏只改一处。
[实测] 导入后 `KNOWN = set(WHITELIST)`，成员一致。
[同族] D-628（漏扫 examples/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Duplicated whitelist knowledge across gates violates C4-C6.** '
    '`check-doc-orphans.py` hardcoded the same 10 macro names as '
    '`check-doc-macro-usage.py`\'s WHITELIST. Import the whitelist instead of '
    'copying it (SP302, D-629).\n'
)
marker = '- **The examples/ scan blind spot hit a SECOND gate '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

