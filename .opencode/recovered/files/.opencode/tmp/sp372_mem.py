import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP372：版本/ABI/能力位审查（aead_version.c）——18 ctx kind 大小表\n'
    '  无遗漏/多余；ABI 检查三项（abi_version/hdr 大小/大小表）；\n'
    '  13 能力位（12 无条件 + SIMD 条件）；测试覆盖 `test_api_core.c:24-28`。\n'
    '  **无缺陷**。build/SP372-VERSION-ABI-FEATURES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP372 — 版本/ABI/能力位审查（aead_version.c）
**排查**：SP371 同族——`aead_check_abi`/`aead_size_table_ok`/`aead_features`。
**结论**：18 ctx kind 大小表无遗漏/多余；ABI 检查三项（abi_version/hdr 大小/
大小表）；13 能力位（12 无条件 + SIMD 条件）；测试覆盖 `test_api_core.c:24-28`。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP372-VERSION-ABI-FEATURES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

