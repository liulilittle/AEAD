import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP452：soft ChaCha20（RFC 8439）实现——block_ietf/xor/permute/\n'
    '  quarter_round 核心原语全部存在；C 编译独立验证：RFC 8439 §2.3.2\n'
    '  keystream KAT OK。**无缺陷**。build/SP452-SOFT-CHACHA20-RFC8439.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP452 — soft ChaCha20 RFC 8439 实现审查
**排查**：SP451 候选——soft ChaCha20 实现。
**结论**：block_ietf/xor/permute/quarter_round 核心原语全部存在；
C 编译独立验证：RFC 8439 §2.3.2 keystream KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP452-SOFT-CHACHA20-RFC8439.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-779 soft ChaCha20 RFC 8439 实现审查
[排查] SP451 候选——soft ChaCha20 实现。
[结论] 无缺陷——block_ietf/xor/permute/quarter_round 核心原语全部存在；
      C 编译独立验证：RFC 8439 §2.3.2 keystream KAT OK。
[判据] keystream 须与 RFC 8439 一致；quarter-round 须 branch-free。
[实测] key/nonce/counter=1 -> 64B keystream 与 RFC 8439 §2.3.2 一致。
[注意] 未验证多块计数器递增与 hchacha20_core。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

