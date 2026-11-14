import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-685 aead_hdr_valid 调用点审计
[排查] SP357 未验证项——`aead_hdr_valid` 的所有调用点。
[结论] 无缺陷——53/53 全部检查返回值（4 处扫描器误报人工确认）；kind 与
      变量类型 53/53 匹配。
[判据] 类型校验 helper 的每个调用点须检查返回值且传对 kind。
[实测] 53/53 检查返回值；53/53 kind 匹配。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **All 53 `aead_hdr_valid` call sites check the return value and pass a "
    "kind matching the context variable; four \"unchecked\" hits from a regex "
    "scan were false positives (`||`-joined and multi-line conditions).** When "
    "auditing a guard function, confirm each hit in the source before "
    "reporting a missing check — a regex that misses `||` or line breaks "
    "reports checked calls as unchecked (SP358, D-685).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

