import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP407：`aead_cipher_key_len_ok` switch 覆盖——AES {16,24,32}、\n'
    '  SM4/CHACHA20 各自常量、default→0；5 个有效 cipher 全覆盖。\n'
    '  **无缺陷**。build/SP407-CIPHER-KEY-LEN-OK-SWITCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP407 — aead_cipher_key_len_ok 的 switch 覆盖审查
**排查**：SP406 候选——枚举-开关对应。
**结论**：AES {16,24,32}、SM4/CHACHA20 各自常量、default→0；
5 个有效 cipher 全覆盖。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP407-CIPHER-KEY-LEN-OK-SWITCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

