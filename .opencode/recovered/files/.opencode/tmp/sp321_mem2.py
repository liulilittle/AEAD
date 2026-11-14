import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-648 TLS 全版本验证
[排查] `ctest -R tls`（12 个测试）。
[结论] 全部无缺陷——TLS 1.0（tls10_handshake）、TLS 1.2（tls12_engine/
     resume/reneg/eddsa_client）、TLS 1.3（tls13_sm4/api_tls_handshake/
     api_tls_sp5）、其他（api_kdf_tls/api_tls_ext/api_tls_legacy/tls_record）。
[判据] TLS 全版本（1.0/1.2/1.3）须有测试覆盖且全过。
[实测] 12/12 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`ctest -R tls` covers TLS 1.0/1.2/1.3 in 12 tests.** '
    '`tls10_handshake` (1.0), `tls12_*` (1.2), `tls13_sm4`/'
    '`api_tls_handshake` (1.3), plus record/ext/legacy/sp5 (SP321, D-648).\n'
)
marker = '- **`qemu-matrix.sh --only smoke` is the fast baseline (22 cases).** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

