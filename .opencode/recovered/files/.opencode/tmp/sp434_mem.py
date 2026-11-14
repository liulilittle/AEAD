import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP434：SP432/433 遗留补验——`sp4_p1305_msg`（34B RFC 8439）+\n'
    '  CBC 双向 soft 一致性 + IV 一致性 + gcm_fused 组合验证。\n'
    '  **无缺陷**。build/SP434-SP432-433-FOLLOWUPS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP434 — SP432/433 遗留项补验
**排查**：SP433 遗留——sp4_p1305_msg 内容、CBC 部分、gcm_fused 组合逻辑。
**结论**：sp4_p1305_msg == RFC 8439（34B）；CBC 双向 soft 一致性 + IV 一致性；
gcm_fused 输出/计数器/GHASH 三重一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP434-SP432-433-FOLLOWUPS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-761 SP432/433 遗留项补验
[排查] SP433 遗留——sp4_p1305_msg 内容、CBC 部分、gcm_fused 组合逻辑。
[结论] 无缺陷——sp4_p1305_msg == RFC 8439（34B）；CBC 双向 soft 一致性 +
      IV 一致性；gcm_fused 输出/计数器/GHASH 三重一致。
[判据] 遗留项须与已验证项同标准；组合验证须覆盖全部输出。
[实测] msg 34B == RFC 8439；CBC encrypt+decrypt 双向一致。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

