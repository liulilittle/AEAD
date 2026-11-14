import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-654 aead_x509_check_host 测试覆盖排查
[排查] `test_x509.c:188-460` 的 `check_host` 覆盖。
[结论] 无缺陷——IPv4/IPv6/前导零/通配符/SAN 缺失/CN 回退均覆盖；
     OpenSSL 差异测试对比。
[判据] 主机名匹配须覆盖 IP/通配符/SAN/CN 边界。
[实测] 覆盖完整。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_x509_check_host` is covered in `test_x509.c:188-460`** '
    '(IPv4/IPv6/leading-zero/wildcard/SAN-absent/CN-fallback) and '
    'differentially tested against OpenSSL (SP327, D-654).\n'
)
marker = '- **CRL/OCSP revocation is a documented scope limit of '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

