import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-649 TLS 版本策略排查（无缺陷）
[排查] 库记录层支持 SSL 3.0/TLS 1.0–1.3（`aead_tls.c:351-355`，非策略禁用）；
     `test_tls_handshake.c:472-491` 版本门测试。
[结论] 无缺陷——SSL 3.0 接受、TLS 1.0/1.1 接受、未知版本拒绝、
     TLS 1.3 不接受 MD5（RFC 8446 s.B.4）。
[判据] 版本处理须有测试覆盖（接受/拒绝边界）。
[实测] 版本门测试已覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The TLS record layer supports SSL 3.0/TLS 1.0-1.3 by design '
    '(capability, not policy).** Version-gate tests live in '
    '`test_tls_handshake.c` (unknown versions rejected, TLS 1.3 rejects '
    'MD5) (SP322, D-649).\n'
)
marker = '- **`ctest -R tls` covers TLS 1.0/1.2/1.3 in 12 tests.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

