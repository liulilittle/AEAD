import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP369：测试钩子审查（use_counts/force_poison/note_use）——\n'
    '  计数器表 13 项 + OOB 钳制到 AUTO；poison id 0xFF 在表外；\n'
    '  force_poison opt-in（无钩子→NOT_SUPPORTED）；原子递增 RELAXED；\n'
    '  armed/disarm 配对；测试覆盖 `test_api_core.c:167-285`。**无缺陷**。\n'
    '  build/SP369-BACKEND-HOOKS-REVIEW.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP369 — 测试钩子审查（use_counts / force_poison / note_use）
**排查**：SP368 同族——`aead_backend_hooks.c` 计数器/poison 钩子。
**结论**：计数器表 13 项 + OOB 钳制到 AUTO；poison id 0xFF 在表外；
force_poison opt-in（无钩子→NOT_SUPPORTED）；原子递增 RELAXED；
armed/disarm 配对；测试覆盖 `test_api_core.c:167-285`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP369-BACKEND-HOOKS-REVIEW.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

