import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-758 aead_x86_selftest 的 KAT 覆盖审查
[排查] SP430 候选——x86 后端的 KAT 覆盖。
[结论] 无缺陷——AES 三档+CTR+GHASH+SM4；三重守卫 + 全路径清零；
      Python 独立验证（FIPS-197/GB/T 32907）。
[判据] KAT 须覆盖该后端的全部加速原语；向量须与权威来源一致。
[实测] AES 三档 == FIPS-197；SM4 == GB/T 32907。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP431 adds no new principle (x86 selftest covered by SP366).
print('memory.md unchanged (no new principle; x86 selftest covered by SP366)')

