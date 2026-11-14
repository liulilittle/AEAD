import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP325：X.509 与 TLS 集成验证——`ctest -R x509` 4/4 PASS；\n'
    '  `aead_x509_verify_chain`（`aead_x509.c:2223`）是 TLS 证书路径验证\n'
    '  入口（含 `purpose_server` 检查）。**无缺陷**。\n'
    '  build/SP325-X509-TLS-INTEGRATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP325 — X.509 与 TLS 集成验证
**排查**：SP324 候选——X.509 与 TLS 集成验证。
**验证**：`ctest -R x509` → **4/4 PASS**；`aead_x509_verify_chain`
（`aead_x509.c:2223`）是 TLS 证书路径验证入口，含 `purpose_server` 检查
（:2283-2293）与 `AEAD_X509_ERR_INVALID_PURPOSE`（:2151）；OpenSSL 差异测试
覆盖 SSL-server purpose。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP325-X509-TLS-INTEGRATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

