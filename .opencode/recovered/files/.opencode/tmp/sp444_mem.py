import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP444：`aead_backend_note_use` 计数——越界→AUTO 槽；\n'
    '  GNU RELAXED/MSVC Increment64/plain；hooks 符号无条件 + 行为 opt-in。\n'
    '  **无缺陷**。build/SP444-BACKEND-NOTE-USE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP444 — aead_backend_note_use 计数语义与 hooks 审查
**排查**：SP443 候选——backend 使用计数与测试钩子。
**结论**：越界→AUTO 槽；GNU RELAXED/MSVC Increment64/plain；
hooks 符号无条件 + 行为 opt-in。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP444-BACKEND-NOTE-USE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-771 aead_backend_note_use 计数语义与 hooks 审查
[排查] SP443 候选——backend 使用计数与测试钩子。
[结论] 无缺陷——越界→AUTO 槽；GNU RELAXED/MSVC Increment64/plain；
      hooks 符号无条件 + 行为 opt-in。
[判据] 计数须无锁安全；越界须吸收到已知槽；钩子须 opt-in。
[实测] g_use_counts[13]；id≥COUNT→AUTO；RELAXED 原子加。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

