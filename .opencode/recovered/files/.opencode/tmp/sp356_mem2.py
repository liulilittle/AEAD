import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-683 aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查
[排查] SP355 未验证项——审查非法输入处理。
[结论] 无缺陷——`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；
`aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方但
无直接测试。
[判据] 非法输入须安全返回（FREE）；公开 helper 须有测试覆盖。
[实测] 非法输入安全返回；aead_ctx_state 为死代码。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_ctx_state` is dead code: declared `AEAD_API` in `aead_common.h:456` '
    'but called nowhere.** `aead_ctx_kind_of` is used by `aead.hpp` (7 sites) and '
    '`aead_key_sane` (`aead_core.c:428`) but has no direct test. A public helper '
    'with no caller may be API surface, but an indexed-return helper with no test '
    'leaves its error path unverified (SP356, D-683).\n'
)
marker = '- **`aead_ctx_state` is dead code: declared `AEAD_API`'
i = s2.index(marker)
# find end of this bullet (the next - ** marker)
j = s2.find("\n- **", i + 1)
# if not found, append at end
if j == -1:
    s2 = s2.rstrip() + "\n" + bullets
else:
    s2 = s2[:j] + "\n" + bullets + s2[j:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

