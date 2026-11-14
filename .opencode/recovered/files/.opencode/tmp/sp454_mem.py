import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP454：soft SHA-256（FIPS 180-4）实现——sha256_block/compress/\n'
    '  compress_bulk 核心原语全部存在；C 编译独立验证：SHA-256("abc") KAT OK。**无缺陷**。\n'
    '  build/SP454-SOFT-SHA256-FIPS180-4.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP454 — soft SHA-256 FIPS 180-4 实现审查
**排查**：SP453 候选——soft SHA-256 实现。
**结论**：sha256_block/compress/compress_bulk 核心原语全部存在；
C 编译独立验证：SHA-256("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP454-SOFT-SHA256-FIPS180-4.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-781 soft SHA-256 FIPS 180-4 实现审查
[排查] SP453 候选——soft SHA-256 实现。
[结论] 无缺陷——sha256_block/compress/compress_bulk 核心原语全部存在；
      C 编译独立验证：SHA-256("abc") KAT OK。
[判据] 消息扩展、64 轮压缩、状态累加须与 FIPS 180-4 一致。
[实测] SHA-256("abc") -> ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad OK。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

