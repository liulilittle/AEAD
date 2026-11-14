import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP326：证书吊销与主机名匹配排查——CRL/OCSP **明确不在范围内**\n'
    '  （`aead_x509.h:30-34`）；主机名匹配已实现（`aead_x509_check_host`，\n'
    '  RFC 6125/9525）。**无缺陷**。build/SP326-REVOCATION-AND-HOSTNAME.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP326 — 证书吊销与主机名匹配排查
**排查**：SP325 候选——证书吊销（CRL/OCSP）与主机名匹配。
**结论**：CRL/OCSP **明确不在范围内**（`aead_x509.h:30-34`，文档化的 scope
limit，调用方带外处理）；主机名匹配**已实现**（`aead_x509_check_host`，
`aead_x509.h:311`，RFC 6125/9525：iPAddress/dNSName/CN 回退）。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP326-REVOCATION-AND-HOSTNAME.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

