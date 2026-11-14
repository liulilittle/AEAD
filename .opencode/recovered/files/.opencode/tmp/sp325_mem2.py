import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-652 X.509 与 TLS 集成验证
[排查] `ctest -R x509`（4 个测试）；`aead_x509_verify_chain` 的 TLS 集成。
[结论] 无缺陷——4/4 PASS；`aead_x509_verify_chain`（`aead_x509.c:2223`）
     含 `purpose_server` 检查；OpenSSL 差异测试覆盖 SSL-server purpose。
[判据] X.509 证书路径验证须有 TLS purpose 检查且被测试覆盖。
[实测] 4/4 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_x509_verify_chain` is the TLS certificate-path entry '
    '(`aead_x509.c:2223`).** It enforces `purpose_server` and reports '
    '`AEAD_X509_ERR_INVALID_PURPOSE`; OpenSSL-diff tests cover it (SP325, '
    'D-652).\n'
)
marker = '- **`aead_tls_suite_status` reports but does not block.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

