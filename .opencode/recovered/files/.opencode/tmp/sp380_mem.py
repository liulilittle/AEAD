import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP380：19 处 `aead_hdr_init` 调用点 kind 一致性核对——\n'
    '  19/19 与上下文类型一致（CCM/CCP/EAX/GCM/OCB/SIV/KEY/CHACHA20/\n'
    '  POLY1305/CMAC/GHASH/POLYVAL/STREAM/XTS/SHA256/HMAC/HKDF）；无错配。\n'
    '  **无缺陷**。build/SP380-HDR-INIT-CALL-SITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP380 — 19 处 aead_hdr_init 调用点 kind 一致性核对
**排查**：SP379 未验证项——逐调用点核对 kind 与上下文类型。
**结论**：19/19 与上下文类型一致（CCM/CCP/EAX/GCM/OCB/SIV/KEY/CHACHA20/
POLY1305/CMAC/GHASH/POLYVAL/STREAM/XTS/SHA256/HMAC/HKDF）；无错配。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP380-HDR-INIT-CALL-SITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

