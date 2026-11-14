import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP400：`aead_cipher_block_size` switch 覆盖——AES/SM4→16、\n'
    '  CHACHA20→32、default（含 NONE）→0；枚举 6 值与契约一致。\n'
    '  **无缺陷**。build/SP400-CIPHER-BLOCK-SIZE-SWITCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP400 — aead_cipher_block_size 的 switch 覆盖审查
**排查**：SP399 候选——枚举-开关对应。
**结论**：AES/SM4→16、CHACHA20→32、default（含 NONE）→0；枚举 6 值
（NONE=0..COUNT=6）与契约一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP400-CIPHER-BLOCK-SIZE-SWITCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

