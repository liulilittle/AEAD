import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP383：35+ clear 函数逐类型覆盖核对——18/18 非 FREE kind\n'
    '  有对应 clear 函数（KEY/SIV/STREAM/XTS/CMAC/GHASH/POLYVAL/\n'
    '  CHACHA20/POLY1305/SHA256/HMAC/HKDF/GCM/CCM/EAX/OCB/CCP/ANY）。\n'
    '  **无缺陷**。build/SP383-CLEAR-FUNCTION-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP383 — 35+ clear 函数逐类型覆盖核对
**排查**：SP382 未验证项——每个非 FREE ctx kind 是否有对应 clear 函数。
**结论**：18/18 非 FREE kind 有对应 clear 函数（KEY/SIV/STREAM/XTS/CMAC/
GHASH/POLYVAL/CHACHA20/POLY1305/SHA256/HMAC/HKDF/GCM/CCM/EAX/OCB/CCP/ANY）。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP383-CLEAR-FUNCTION-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

