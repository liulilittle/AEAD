import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-631 blocks() 重复知识
[症状] `blocks()` 在 3 个脚本（enums/structs/typedefs）中**逐字相同**
     （hash `940902f1`），新增围栏类型或调整正则需改 3 处，漏改即产生
     扫描盲区（违反 C4-C6）。
[根因] 复制粘贴而非共享模块。
[判据] ① 单一事实源；
     ② 判据：新增围栏类型只改一处。
[实测] 提取到 `docgate_common.py` 后三个门禁共用同一函数对象。
[同族] D-630（documented_files() 重复知识）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Duplicated `blocks()` across three gates was another C4-C6 '
    'violation.** Extract it into `docgate_common.py` too (SP304, D-631).\n'
)
marker = '- **Duplicated `documented_files()` across three gates was a C4-C6 '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

