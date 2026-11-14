import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-632 code_blocks() 与 blocks() 同一概念两种实现
[症状] `check-doc-signatures.py` 的 `code_blocks()` 支持 `~~~` 围栏，
     `docgate_common.py` 的 `blocks()` 不支持——同一概念两种实现（C4-C6）。
[根因] 复制后各自演化。
[判据] ① 单一事实源；
     ② 判据：新增围栏类型只改一处。
[实测] 统一后 `blocks()` 支持 `~~~`，`check-doc-signatures.py` 使用共享函数。
[同族] D-631（blocks() 重复知识）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The same "extract fenced blocks" concept had two implementations '
    '(`code_blocks` vs `blocks`).** Unify on the shared one and support both '
    '``` and `~~~` fences (SP305, D-632).\n'
)
marker = '- **Duplicated `blocks()` across three gates was another C4-C6 '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

