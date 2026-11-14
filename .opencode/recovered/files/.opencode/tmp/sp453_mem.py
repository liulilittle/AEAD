import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP453：soft Poly1305（RFC 8439 §2.5.2）实现——p1305_init/block/\n'
    '  poly1305_soft 核心原语全部存在；C 编译独立验证：RFC 8439 §2.5.2\n'
    '  标签 KAT OK。**无缺陷**。build/SP453-SOFT-POLY1305-RFC8439.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP453 — soft Poly1305 RFC 8439 §2.5.2 实现审查
**排查**：SP452 候选——soft Poly1305 实现。
**结论**：p1305_init/block/poly1305_soft 核心原语全部存在；
C 编译独立验证：RFC 8439 §2.5.2 标签 KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP453-SOFT-POLY1305-RFC8439.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-780 soft Poly1305 RFC 8439 §2.5.2 实现审查
[排查] SP452 候选——soft Poly1305 实现。
[结论] 无缺陷——p1305_init/block/poly1305_soft 核心原语全部存在；
      C 编译独立验证：RFC 8439 §2.5.2 标签 KAT OK。
[判据] tag 须与 RFC 8439 一致；h+-p 须常量时间选择。
[实测] key 85d6be78..49f51b / msg "Cryptographic Forum Research Group" ->
      tag a8061dc1305136c6c22b8baf0c0127a9 OK。
[注意] 初次测试-harness 有两处笔误（key 字节 22-23、want[] 7-15），
      修正后全部通过；实现本身无缺陷。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

