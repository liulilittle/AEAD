import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP457：soft SHA-3 / Keccak-f[1600]（FIPS 202）实现——\n'
    '  aead_keccak_f1600 24 轮 theta/rho/pi/chi/iota 全对齐；\n'
    '  C 编译独立验证：SHA3-256("abc") KAT OK。**无缺陷**。\n'
    '  build/SP457-SOFT-SHA3-FIPS202.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP457 — soft SHA-3 / Keccak-f[1600] FIPS 202 实现审查
**排查**：SP456 候选——soft SHA-3 实现。
**结论**：aead_keccak_f1600 24 轮 theta/rho/pi/chi/iota 全对齐；
C 编译独立验证：SHA3-256("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP457-SOFT-SHA3-FIPS202.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-784 soft SHA-3 / Keccak-f[1600] FIPS 202 实现审查
[排查] SP456 候选——soft SHA-3 实现。
[结论] 无缺陷——aead_keccak_f1600 24 轮 theta/rho/pi/chi/iota 全对齐；
      C 编译独立验证：SHA3-256("abc") KAT OK。
[判据] theta/rho/pi/chi/iota 均须与 FIPS 202 一致；24 轮 rndc 常量须正确。
[实测] SHA3-256("abc") -> 3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532 OK。
[注意] 测试-harness want[] 数组曾因手工抄写出现笔误，改用 Python
      hashlib 生成精确数组后全部通过；实现本身无缺陷。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

