import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-689 backend 名称往返一致性审查（name ↔ parse）
[排查] SP361 同族——`aead_backend_name` 与 `aead_backend_from_name` 互逆映射。
[结论] 无缺陷——13/13 往返 0 失败；parse 表 26 条目（13 规范名 + 13 别名）；
      大小写不敏感；NULL/未知拒绝；测试覆盖完整。
[判据] 枚举↔字符串的互逆映射须往返一致；别名须显式声明。
[实测] 13/13 往返 0 失败；13 别名均为预期。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_name` and `aead_backend_from_name` round-trip exactly: "
    "13/13 canonical names parse back to their own backend, and the parse "
    "table carries 13 deliberate aliases (`aes`, `c`, `neon`, `rvv`, ...) "
    "with case-insensitive matching.** When a string table is the inverse of "
    "a name function, verify the round trip by parsing both tables and "
    "cross-checking, not by reading — an alias that maps to the wrong id is "
    "invisible until a caller uses it (SP362, D-689).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

