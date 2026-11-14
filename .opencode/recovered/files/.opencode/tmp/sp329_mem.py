import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP329：异步示例运行验证——`async_file_encrypt` seal/open 往返 OK\n'
    '  （8192→8220→8192）；echo client/server 握手失败根因为端口 18443 被\n'
    '  nginx 占用（环境冲突，非缺陷）。build/SP329-ASYNC-EXAMPLES-RUNTIME.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP329 — 异步示例运行验证
**排查**：SP328 候选——异步示例运行验证（SP328 仅验证构建产物存在）。
**结论**：`async_file_encrypt` seal/open **往返 OK**（8192→8220→8192 字节）；
`async_echo_client`/`server` 握手失败（`TLS handshake failed [aead.tls:3]`）
根因为**端口 18443 被 nginx 占用**（`ss -tlnp` 显示 nginx pid 886431 监听），
**环境冲突，非代码缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP329-ASYNC-EXAMPLES-RUNTIME.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

