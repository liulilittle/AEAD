import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP390：`aead_hdr_sane` 调用方覆盖与五重检查——NULL/kind/magic/abi/\n'
    '  `state<=FINAL(4)`；4 处调用（kind_of/state/key_sane）；\n'
    '  枚举 0..4 全覆盖。**无缺陷**。build/SP390-HDR-SANE-CALLSITE-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP390 — aead_hdr_sane 调用方覆盖与五重检查审查
**排查**：SP389 同族候选——`aead_hdr_sane`。
**结论**：五重检查 NULL/kind/magic/abi/`state<=FINAL(4)`；4 处调用
（kind_of/state/key_sane）；枚举 0..4 全覆盖。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP390-HDR-SANE-CALLSITE-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

