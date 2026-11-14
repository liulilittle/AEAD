import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-721 aead_key_encrypt_block 的 ops 调用完整性审查
[排查] SP381/SP393 同族——ops 字段使用与回退。
[结论] 无缺陷——SM4/AES 双路径 + NULL 回退 soft + note_use；与
      `aead_block_api.c:78-98` 模式一致；`aead_backend_ops` 24 字段
      APPEND-ONLY。
[判据] ops 表 NULL 槽须有 portable 回退；同型实现须模式一致。
[实测] 两处实现逐路径对比一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP394 adds no new principle (ops NULL-fallback covered by SP378/SP381).
print('memory.md unchanged (no new principle; ops fallback covered by SP378/SP381)')

