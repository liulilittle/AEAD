import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP450：soft AES-128/192/256（FIPS-197）实现——expand_key/encrypt/\n'
    '  decrypt 8 原语全部存在；C 编译独立验证：AES-128 KAT OK、encrypt->decrypt\n'
    '  往返 OK、轮数 10/12/14 正确。**无缺陷**。build/SP450-SOFT-AES-FIPS197.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP450 — soft AES FIPS-197 实现审查
**排查**：SP449 候选——soft AES 实现。
**结论**：expand_key/encrypt/decrypt 8 原语全部存在；
C 编译独立验证：AES-128 FIPS-197 KAT OK、encrypt->decrypt 往返 OK、
轮数 10/12/14 正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP450-SOFT-AES-FIPS197.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-777 soft AES FIPS-197 实现审查
[排查] SP449 候选——soft AES 实现。
[结论] 无缺陷——expand_key/encrypt/decrypt 8 原语全部存在；
      C 编译独立验证：AES-128 KAT OK、往返 OK、轮数正确。
[判据] 加解密须为互逆；密钥扩展 rcon/w 轮数须符合 FIPS-197。
[实测] AES-128 key 000102..0f -> ct 69c4e0d8..c55a OK；decrypt(encrypt(pt)) == pt。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

