import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-687 aead_status_str switch 覆盖完整性审查
[排查] SP359 同族——审查 `aead_status_str` 的 switch 覆盖。
[结论] 无缺陷——枚举 20 个状态码，switch 20/20 完整覆盖（无遗漏/多余/重复
      + default）；测试覆盖全枚举 + 未知值 + 不含数字/负号。
[判据] 状态字符串表须覆盖全部枚举值，未知值须安全返回。
[实测] 20/20 覆盖；未知值 → "unknown status"。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_status_str` covers all 20 `aead_status` values with a `default` "
    "\"unknown status\"; the test sweeps the enum and checks the strings carry "
    "no digits or minus signs.** A status-to-string table must be verified "
    "against the enum by parsing both and diffing, not by eye — a missing "
    "case silently returns the default for a real error code (SP360, D-687).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

