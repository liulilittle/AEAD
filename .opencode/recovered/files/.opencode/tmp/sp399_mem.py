import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP399：`block_key_get` 的 `want_sm4` 校验——NULL/hdr_valid/\n'
    '  cipher↔want_sm4 一致/AES rounds∈{10,12,14}/poison 拒绝；\n'
    '  9/9 向量正确。**无缺陷**。build/SP399-BLOCK-KEY-GET-VALIDATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP399 — block_key_get 的 want_sm4 校验审查
**排查**：SP397 未验证项——cipher/want_sm4 一致性。
**结论**：NULL/hdr_valid/cipher↔want_sm4 一致/AES rounds∈{10,12,14}/
poison 拒绝；9/9 向量正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP399-BLOCK-KEY-GET-VALIDATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

