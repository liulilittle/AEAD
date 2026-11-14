import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP447：`aead_ct_*` 域——memcmp 常量时间 + is_zero 无分支 +\n'
    '  eq_u8 包装；12 文件调用。**无缺陷**（SP345 死代码结论已推翻）。\n'
    '  build/SP447-CT-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP447 — aead_ct_* 域审查
**排查**：SP446 候选——ct 域函数。
**结论**：memcmp 常量时间（无提前退出）+ is_zero 无分支 + eq_u8 包装；
12 文件调用。**无缺陷**（SP345 死代码结论已推翻）。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP447-CT-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-774 aead_ct_* 域审查
[排查] SP446 候选——ct 域函数。
[结论] 无缺陷——memcmp 常量时间（无提前退出）+ is_zero 无分支 + eq_u8 包装；
      12 文件调用。
[判据] 常量时间比较须无数据依赖分支；is_zero 须无分支。
[实测] diff |= 无提前退出；(v-1)>>31&1 无分支。
[注意] SP345 死代码结论已被推翻（aead_ct_eq_u8 有调用方）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

