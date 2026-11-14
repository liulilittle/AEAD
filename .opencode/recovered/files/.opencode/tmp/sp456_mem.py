import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP456：soft SHA-1 / SHA-512（FIPS 180-4）实现——block/compress/\n'
    '  compress_bulk 核心原语全部存在；C 编译独立验证：SHA-1("abc") + '
    'SHA-512("abc") KAT OK。**无缺陷**。build/SP456-SOFT-SHA1-SHA512-FIPS180-4.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP456 — soft SHA-1 / SHA-512 FIPS 180-4 实现审查
**排查**：SP455 候选——soft SHA-1/SHA-512 实现。
**结论**：sha1/sha512 block/compress/compress_bulk 核心原语全部存在；
C 编译独立验证：SHA-1("abc") + SHA-512("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP456-SOFT-SHA1-SHA512-FIPS180-4.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-783 soft SHA-1 / SHA-512 FIPS 180-4 实现审查
[排查] SP455 候选——soft SHA-1/SHA-512 实现。
[结论] 无缺陷——block/compress/compress_bulk 核心原语全部存在；
      C 编译独立验证：SHA-1("abc") + SHA-512("abc") KAT OK。
[判据] 消息扩展、64/80 轮压缩、状态累加须与 FIPS 180-4 一致。
[实测] SHA-1("abc") -> a9993e364706816aba3e25717850c26c9cd0d89d OK；
      SHA-512("abc") -> ddaf35a193617aba...c49f OK。
[注意] 测试-harness want[] 数组曾因手工抄写出现笔误，改用 Python
      hashlib 生成精确数组后全部通过；实现本身无缺陷。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

