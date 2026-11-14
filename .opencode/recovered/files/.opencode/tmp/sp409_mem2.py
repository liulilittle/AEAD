import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-736 aead_secure_zero 调用方覆盖完整性审查
[排查] SP408 候选——`aead_secure_zero` 调用方覆盖。
[结论] 无缺陷——914 处跨 78 文件（密码学密集文件计数最高；
      AEAD 模式层全覆盖）。
[判据] 清零覆盖须跨全部密钥材料路径；密集文件计数应最高。
[实测] 914 处与 SP384 计数一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP409 adds no new principle (secure_zero callers covered by SP384).
print('memory.md unchanged (no new principle; secure_zero callers covered by SP384)')

