import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP449：`aead_secure_zero` 三路径（volatile 128/64/字节）正确；\n'
    '  `aead_ranges_overlap` 与 `partial_overlap` 语义矛盾（a==b 时前者返\n'
    '  1，后者返 0）且无调用方（死代码）；`wipe128_t`/`block_api` 不存在。\n'
    '  **无缺陷（secure_zero）；发现 1 处语义矛盾+死代码**。\n'
    '  build/SP449-SECURE-ZERO-OVERLAP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP449 — aead_secure_zero/ranges_overlap 语义审查
**排查**：SP448 候选——secure_zero/overlap 域。
**结论**：secure_zero 三路径（volatile 128/64/字节）正确；
ranges_overlap 与 partial_overlap 语义矛盾（a==b 时前者返 1，后者返
0）且无调用方（死代码）；wipe128_t/block_api 不存在。
**无缺陷（secure_zero）；发现 1 处语义矛盾+死代码**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP449-SECURE-ZERO-OVERLAP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-776 aead_secure_zero/ranges_overlap 语义审查
[排查] SP448 候选——secure_zero/overlap 域。
[结论] secure_zero 三路径正确（volatile，禁止优化）；ranges_overlap 与
      partial_overlap 语义矛盾（a==b 时矛盾）且无调用方（死代码）。
[判据] 同一数据（re ranges overlap）须语义一致；死代码须清理。
[实测] partial_overlap 5 处调用方；ranges_overlap 0 处调用方。
[注意] wipe128_t/block_api 均不存在（前序引用为误记）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

