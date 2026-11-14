import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP327：`aead_x509_check_host` 测试覆盖排查——`test_x509.c:188-460`\n'
    '  已覆盖 IPv4/IPv6/前导零/通配符/SAN 缺失/CN 回退；OpenSSL 差异测试。\n'
    '  **无缺陷**。build/SP327-HOSTNAME-TEST-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP327 — aead_x509_check_host 测试覆盖排查
**排查**：SP326 候选——`aead_x509_check_host` 测试覆盖（RFC 6125 通配符边界）。
**结论**：`test_x509.c:188-460` 已覆盖 IPv4/IPv6/前导零/通配符/SAN 缺失/
CN 回退/`hostname_matches`；`test_x509_openssl_diff.c:158-162` 与 OpenSSL
对比。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP327-HOSTNAME-TEST-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

