import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP442：`aead_status_str` 域——20 cases 全覆盖 status 枚举（0 缺失）；\n'
    '  default "unknown status"。**无缺陷**。build/SP442-STATUS-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP442 — aead_status_str 域审查
**排查**：SP441 候选——status 域函数。
**结论**：20 cases 全覆盖 status 枚举（0 缺失）；default "unknown status"。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP442-STATUS-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-769 aead_status_str 域审查
[排查] SP441 候选——status 域函数。
[结论] 无缺陷——20 cases 全覆盖 status 枚举（0 缺失）；default "unknown status"。
[判据] switch 须覆盖全部枚举；未知值须显式。
[实测] 20/20 status 覆盖（OK=0, ERR -1..-19）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

