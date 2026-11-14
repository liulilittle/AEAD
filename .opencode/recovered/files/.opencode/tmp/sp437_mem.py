import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP437：`aead_backend_compiled` ≡ `has_table`；`aead_ops_for` 越界→SOFT；\n'
    '  `g_backend_tables` 13 槽两架构分支均对齐；POISON 0xFF 越界安全。\n'
    '  **无缺陷**。build/SP437-BACKEND-TABLE-EQUIV.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP437 — backend compiled/ops_for/tables 等价性与越界审查
**排查**：SP436 候选——后端编译/表/越界路径。
**结论**：compiled ≡ has_table；ops_for 越界→SOFT；g_backend_tables 13 槽
两架构分支均对齐（0 超量 0 不足）；POISON 0xFF 越界安全。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP437-BACKEND-TABLE-EQUIV.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-764 backend compiled/ops_for/tables 等价性与越界审查
[排查] SP436 候选——后端编译/表/越界路径。
[结论] 无缺陷——compiled ≡ has_table；ops_for 越界→SOFT；
      g_backend_tables 13 槽两架构分支均对齐；POISON 0xFF 越界安全。
[判据] 表槽数须等于 TABLE_LEN；越界须返回非 NULL 表。
[实测] 两架构分支各 13 项 == TABLE_LEN 13。
[注意] 含 #if/#else 的表须解析预处理后计数，否则误计。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

