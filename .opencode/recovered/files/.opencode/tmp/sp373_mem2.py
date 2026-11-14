import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-700 aead_hdr_sane 四重检查与 hdr 字段边界审查
[排查] SP372 同族——`aead_hdr_sane` 检查逻辑 + `aead_hdr` 布局。
[结论] 无缺陷——hdr 布局 16 字节 + 静态断言；五重检查（NULL/kind/magic/
      abi/state）全部存在；字段容量足够；magic 基值 0x41454144；测试覆盖完整。
[判据] 上下文头校验须覆盖 NULL/枚举越界/magic 绑定/ABI/状态范围；布局须
       有静态断言。
[实测] 5/5 检查存在；16 字节布局 + 断言。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_hdr_sane` performs five checks (NULL, kind < COUNT, "
    "magic == BASE ^ kind, abi == ABI_VERSION, state <= FINAL) over a 16-byte "
    "`aead_hdr` with a static size assert.** A context header check that "
    "omits the magic binding or the state range lets a stale or foreign "
    "pointer read garbage fields as if valid — enumerate every check against "
    "the struct layout, not just the NULL test (SP373, D-700).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

