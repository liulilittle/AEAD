import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP322：TLS 版本策略排查——记录层支持 SSL 3.0/TLS 1.0–1.3（非策略禁用）；\n'
    '  `test_tls_handshake.c:472-491` 已验证版本门（未知版本拒绝、TLS 1.3\n'
    '  不接受 MD5）。**无缺陷**。build/SP322-TLS-VERSION-POLICY-NO-DEFECT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP322 — TLS 版本策略排查（无缺陷）
**排查**：SP321 候选——TLS 1.0/1.1 禁用策略验证。
**结论**：库记录层支持 SSL 3.0/TLS 1.0–1.3（`aead_tls.c:351-355`，非策略
禁用，而是记录层能力）；`test_tls_handshake.c:472-491` 已验证版本门
（SSL 3.0 接受、TLS 1.0/1.1 接受、未知版本拒绝、TLS 1.3 不接受 MD5）。
**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP322-TLS-VERSION-POLICY-NO-DEFECT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

