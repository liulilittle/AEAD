import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP323：TLS 1.0/1.1 套件禁用排查——`aead_tls_suite_status()` 提供套件\n'
    '  状态分类（RFC 7465/8996/10015/9150 引用）；`test_tls_record.c:183-225`\n'
    '  已验证。**无缺陷**。build/SP323-TLS-SUITE-STATUS-NO-DEFECT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP323 — TLS 1.0/1.1 套件禁用排查（无缺陷）
**排查**：SP322 候选——TLS 1.0/1.1 套件禁用（RC4/3DES）。
**结论**：`aead_tls_suite_status()`（`aead_tls.h:243`）提供套件状态分类，
每条规则引用 RFC（7465/8996/10015/9150）；`test_tls_record.c:183-225` 已
验证 DEPRECATED/DISCOURAGED/OK/NOT_A_CIPHER/UNASSIGNED。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP323-TLS-SUITE-STATUS-NO-DEFECT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

