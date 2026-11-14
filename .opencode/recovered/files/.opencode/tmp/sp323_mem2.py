import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-650 TLS 1.0/1.1 套件禁用排查（无缺陷）
[排查] `aead_tls_suite_status()`（`aead_tls.h:243`）套件状态分类；
     `test_tls_record.c:183-225` 测试覆盖。
[结论] 无缺陷——RFC 7465（RC4）/8996（TLS 1.0/1.1-only）/10015（static RSA/
     FFDH）/9150（SHA256_SHA256）均分类为 DEPRECATED/DISCOURAGED。
[判据] 废弃套件须有状态分类且被测试覆盖。
[实测] 分类与测试均存在。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_tls_suite_status()` classifies suites by RFC '
    '(7465/8996/10015/9150).** RC4 and TLS 1.0/1.1-only suites are '
    'DEPRECATED; static RSA/FFDH are DEPRECATED; static ECDH/ephemeral '
    'FFDH are DISCOURAGED (SP323, D-650).\n'
)
marker = '- **The TLS record layer supports SSL 3.0/TLS 1.0-1.3 by design '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

