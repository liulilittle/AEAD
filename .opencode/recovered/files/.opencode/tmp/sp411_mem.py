import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP411：`aead_key_dbl` 调用方覆盖与重复实现——2 处调用；与\n'
    '  `aead_dbl_128` 语义等价（8/8 向量）但**重复实现**（违反 C7-C9，\n'
    '  `aead_api_internal.h:60-67` 明确禁止复制）。**缺陷**。\n'
    '  build/SP411-KEY-DBL-CALLERS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP411 — aead_key_dbl 调用方覆盖与重复实现审查
**排查**：SP410 候选——`aead_key_dbl` 调用方与实现。
**结论**：2 处调用；与 `aead_dbl_128` 语义等价（8/8 向量）但**重复实现**
（违反 C7-C9，`aead_api_internal.h:60-67` 明确禁止复制）。**缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP411-KEY-DBL-CALLERS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

