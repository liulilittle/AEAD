import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP451：soft SM4（GB/T 32907-2016）实现——expand_key/encrypt/decrypt\n'
    '  核心原语全部存在；C 编译独立验证：GB/T 32907 KAT OK、encrypt->decrypt\n'
    '  往返 OK。**无缺陷**。build/SP451-SOFT-SM4-GBT32907.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP451 — soft SM4 GB/T 32907-2016 实现审查
**排查**：SP450 候选——soft SM4 实现。
**结论**：expand_key/encrypt/decrypt 核心原语全部存在；
C 编译独立验证：GB/T 32907 KAT OK、encrypt->decrypt 往返 OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP451-SOFT-SM4-GBT32907.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-778 soft SM4 GB/T 32907-2016 实现审查
[排查] SP450 候选——soft SM4 实现。
[结论] 无缺陷——核心原语全部存在；
C 编译独立验证：GB/T 32907 KAT OK、encrypt->decrypt 往返 OK。
[判据] 加解密须为互逆；密钥扩展须符合 GB/T 32907。
[实测] key/pt=0123456789abcdeffedcba9876543210 -> ct=681edf34d206965e86b3e94f536e4246 OK。
[注意] S-box 查表非 constant-time，文档已说明由 GFNI/NEON 后端提供 constant-time 路径。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

