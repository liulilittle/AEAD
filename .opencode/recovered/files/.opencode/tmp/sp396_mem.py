import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP396：`block_decrypt` 调用方覆盖与模式层 decrypt ops——\n'
    '  3 处调用（单块/in-place/distinct 批量）；`aes_decrypt_block` 14 处、\n'
    '  `sm4_decrypt_block` 12 处、`*_decrypt_blocks` 各 3 处。**无缺陷**。\n'
    '  build/SP396-BLOCK-DECRYPT-CALLSITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP396 — block_decrypt 调用方覆盖与模式层 decrypt ops 使用审查
**排查**：SP395 未验证项——`block_decrypt` 与 decrypt ops。
**结论**：3 处调用（单块/in-place/distinct 批量）；`aes_decrypt_block` 14 处、
`sm4_decrypt_block` 12 处、`*_decrypt_blocks` 各 3 处。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP396-BLOCK-DECRYPT-CALLSITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

