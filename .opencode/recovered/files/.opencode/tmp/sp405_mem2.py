import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-732 aead_key_sane 调用方覆盖审查
[排查] SP404 候选——`aead_key_sane` 调用方与安全默认。
[结论] 无缺陷——3 处公开访问器（cipher/backend/rounds），失败返回
      NONE/AUTO/0 安全默认。
[判据] 访问器失败路径须返回"空"值，不泄漏损坏上下文。
[实测] 3 处调用全覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP405 adds no new principle (key_sane covered by SP375).
print('memory.md unchanged (no new principle; key_sane covered by SP375)')

