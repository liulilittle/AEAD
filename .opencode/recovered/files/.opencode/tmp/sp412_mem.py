import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP412：`aead_key_encrypt_block` soft 回退 `note_use` 计数语义——\n'
    '  2 处 `note_use(SOFT)`（index 1）；表钳制 + 原子递增；符合 SCOPE\n'
    '  契约。**无缺陷**。build/SP412-KEY-ENCRYPT-SOFT-NOTE-USE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP412 — aead_key_encrypt_block 的 soft 回退 note_use 计数语义审查
**排查**：SP411 候选——soft 回退的 `note_use` 计数语义。
**结论**：2 处 `note_use(SOFT)`（index 1）；表钳制 + 原子递增；
符合 SCOPE 契约。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP412-KEY-ENCRYPT-SOFT-NOTE-USE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

