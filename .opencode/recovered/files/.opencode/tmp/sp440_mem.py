import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP440：`aead_mode_*` 域——16 cases 全覆盖 mode 枚举（0 缺失）；\n'
    '  default "unknown"。**无缺陷**。build/SP440-MODE-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP440 — aead_mode_* 域审查
**排查**：SP439 候选——mode 域函数。
**结论**：16 cases 全覆盖 mode 枚举（0 缺失）；default "unknown"。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP440-MODE-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-767 aead_mode_* 域审查
[排查] SP439 候选——mode 域函数。
[结论] 无缺陷——16 cases 全覆盖 mode 枚举（0 缺失）；default "unknown"。
[判据] switch 须覆盖全部枚举；未知值须显式。
[实测] 16/16 mode 覆盖（NONE=0..XCHACHA20_POLY1305=15）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

