import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP432：`aead_arm_selftest` KAT 覆盖——AES 三档+CTR/CBC+SM4+GHASH；\n'
    '  绝对 KAT + soft 一致性 + 全路径清零；Python 独立验证\n'
    '  （FIPS-197/GB/T 32907/NIST GCM）。**无缺陷**。\n'
    '  build/SP432-ARM-SELFTEST-KAT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP432 — aead_arm_selftest 的 KAT 覆盖审查
**排查**：SP431 候选——ARM 后端的 KAT 覆盖。
**结论**：AES 三档+CTR/CBC+SM4+GHASH；绝对 KAT + soft 一致性 + 全路径清零；
Python 独立验证（FIPS-197/GB/T 32907/NIST GCM）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP432-ARM-SELFTEST-KAT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-759 aead_arm_selftest 的 KAT 覆盖审查
[排查] SP431 候选——ARM 后端的 KAT 覆盖。
[结论] 无缺陷——AES 三档+CTR/CBC+SM4+GHASH；绝对 KAT + soft 一致性 + 全路径清零；
      Python 独立验证（FIPS-197/GB/T 32907/NIST GCM）。
[判据] KAT 须覆盖该后端全部加速原语；向量须与权威来源一致。
[实测] AES 三档 == FIPS-197；SM4 == GB/T 32907；GHASH == NIST GCM 用例 2。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

