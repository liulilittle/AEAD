import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP321：TLS 全版本验证——12/12 TLS 测试 PASS（TLS 1.0 `tls10_handshake`、\n'
    '  TLS 1.2 `tls12_*`、TLS 1.3 `tls13_sm4`/`api_tls_handshake`、\n'
    '  `tls_record`）。**无缺陷**。build/SP321-TLS-VERSION-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP321 — TLS 全版本验证
**排查**：SP320 候选——TLS 全版本验证。
**验证**：`ctest -R tls` → **12/12 PASS**：
- TLS 1.0：`tls10_handshake`；
- TLS 1.2：`tls12_engine`/`tls12_resume`/`tls12_reneg`/`tls12_eddsa_client`；
- TLS 1.3：`tls13_sm4`/`api_tls_handshake`/`api_tls_sp5`；
- 其他：`api_kdf_tls`/`api_tls_ext`/`api_tls_legacy`/`tls_record`。
**结论**：**无缺陷**。TLS 全版本（1.0/1.2/1.3）测试覆盖完整。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP321-TLS-VERSION-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

