import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-630 documented_files() 重复知识
[症状] `documented_files()` 在 3 个脚本（args/commands/values）中**逐字相同**
     （hash `cdf122e2`），新增扫描根需改 3 处，漏改即产生 SP298 同族盲区。
[根因] 复制粘贴而非共享模块（违反 C4-C6）。
[判据] ① 单一事实源；
     ② 判据：新增扫描根只改一处。
[实测] 提取为 `scripts/docgate_common.py` 后三个门禁共用同一函数对象。
[同族] D-629（白名单重复知识）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Duplicated `documented_files()` across three gates was a C4-C6 '
    'violation.** Extract shared helpers into `scripts/docgate_common.py` so a '
    'scan-root change lands once (SP303, D-630).\n'
)
marker = '- **Duplicated whitelist knowledge across gates violates C4-C6.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

