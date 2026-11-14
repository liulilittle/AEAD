import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-757 aead_soft_selftest 的 KAT 覆盖审查
[排查] SP429 候选——soft 后端的 KAT 覆盖。
[结论] 无缺陷——AES-128（FIPS-197）+ SHA-256（abc）；双向验证 + 全路径清零；
      Python 计算验证通过。
[判据] KAT 向量须与权威来源一致；失败路径须清零密钥材料。
[实测] SHA-256 计算值 == KAT；AES 向量 == FIPS-197。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_soft_selftest` carries the AES-128 FIPS-197 Appendix C.1 "
      "vector (key 000102..0f, ct 69c4e0d8..c55a) both directions and the "
      "SHA-256(\"abc\") digest, zeroing `rk`/`dig` on every path.** When "
      "auditing a selftest, verify the vectors against an independent "
      "implementation (hashlib/pycryptodome), not just against the code — "
      "and confirm every exit path wipes the key schedule (SP430, D-757).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

