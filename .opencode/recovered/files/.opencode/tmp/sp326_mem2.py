import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-653 证书吊销与主机名匹配排查
[排查] CRL/OCSP 支持；主机名（SAN/CN）匹配。
[结论] CRL/OCSP 明确不在范围内（`aead_x509.h:30-34`）；主机名匹配已实现
     （`aead_x509_check_host`，RFC 6125/9525）。无缺陷。
[判据] 范围外功能须文档化；主机名匹配须遵循 RFC 6125。
[实测] 文档化 + 实现均存在。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **CRL/OCSP revocation is a documented scope limit of '
    '`aead_x509` (`aead_x509.h:30-34`); hostname matching '
    '(`aead_x509_check_host`, RFC 6125/9525) is implemented.** Do not '
    'report the missing revocation as a defect (SP326, D-653).\n'
)
marker = '- **`aead_x509_verify_chain` is the TLS certificate-path entry '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

