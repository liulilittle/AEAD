import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-656 异步示例运行验证
[排查] `async_file_encrypt` seal/open；`async_echo_client/server` 握手。
[结论] `async_file_encrypt` 往返 OK（8192→8220→8192）。echo client/server
      握手失败根因为**端口 18443 被 nginx 占用**（环境冲突，非缺陷）。
[判据] 示例须能运行（非仅构建）；端口冲突须与环境缺陷区分。
[实测] file_encrypt 往返 OK；echo 失败为端口占用。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Async examples: `async_file_encrypt` seal/open round-trips; the echo '
    'pair fails only because port 18443 is occupied by nginx on this host '
    '(environment, not a defect).** Always check `ss -tlnp` for a port '
    'conflict before blaming the TLS handshake (SP329, D-656).\n'
)
marker = '- **`build/async-usability` is Debug+ASan, so `pq_slhdsa` is ~100x '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

