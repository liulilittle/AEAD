import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-633 门禁扫描范围排查（无缺陷）
[排查] `blocks()` 未闭合围栏行为；18 个脚本 `ROOT` 常量一致性；
     `check-doc-api-comments.py`/`check-doc-field-comments.py`/`check-doc-enum-comments.py`/
     `check-internal-comments.py`/`check-macro-shifts.py` 扫描范围。
[结论] 全部无缺陷——`blocks()` 是纯提取器；`ROOT` 全为 `/mnt/f/AEAD`；
     各门禁扫描范围正确。
[判据] 扫描范围须覆盖其设计目标（API 页/头文件/源码）。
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
    '- **Audit the scan scope of every gate against its design target.** '
    '`docs/api` gates must scan `docs/api`; header gates must scan '
    '`include/aead`; source gates must scan `src`. A gate that scans a '
    'different root than its target is a blind spot (SP306, D-633).\n'
)
marker = '- **The same "extract fenced blocks" concept had two implementations '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

