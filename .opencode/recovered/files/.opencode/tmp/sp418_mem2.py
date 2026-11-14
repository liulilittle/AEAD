import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-745 aead_backend_note_use 调用点覆盖完整性审查
[排查] SP417 候选——`note_use` 的调用点覆盖。
[结论] 无缺陷——75 处真实调用跨 11 文件；SOFT:40/NEON:8/宏:9；
      6 类原语全覆盖。
[判据] 每类原语的 dispatch 点须有 note_use；注释提及不计。
[实测] 去注释后 75 处；分布合理。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP418 adds no new principle (note_use callers covered by SP370).
print('memory.md unchanged (no new principle; note_use callers covered by SP370)')

