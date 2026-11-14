import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP433：`aead_sp4_selftest` KAT 覆盖——5 架构 + AES/CTR/CBC/\n'
    '  ChaCha/GHASH/Poly1305/GCM；绝对 KAT + soft 一致性；\n'
    '  Python 独立验证（FIPS-197/RFC 8439/NIST GCM）。**无缺陷**。\n'
    '  build/SP433-SP4-SELFTEST-KAT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP433 — aead_sp4_selftest 的 KAT 覆盖审查
**排查**：SP432 候选——SP4 后端的 KAT 覆盖。
**结论**：5 架构 + AES/CTR/CBC/ChaCha/GHASH/Poly1305/GCM；绝对 KAT + soft 一致性；
Python 独立验证（FIPS-197/RFC 8439/NIST GCM）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP433-SP4-SELFTEST-KAT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-760 aead_sp4_selftest 的 KAT 覆盖审查
[排查] SP432 候选——SP4 后端的 KAT 覆盖。
[结论] 无缺陷——5 架构 + AES/CTR/CBC/ChaCha/GHASH/Poly1305/GCM；
      绝对 KAT + soft 一致性；Python 独立验证（FIPS-197/RFC 8439/NIST GCM）。
[判据] KAT 须覆盖该后端全部加速原语；向量须与权威来源一致。
[实测] AES == FIPS-197；ChaCha/GHASH/Poly1305 == RFC 8439/NIST。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

