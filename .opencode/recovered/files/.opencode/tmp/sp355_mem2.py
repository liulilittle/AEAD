import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-682 aead_common.h 公开 helper 调用点与契约扫描
[排查] SP354 候选——`aead_common.h` 公开 helper。
[结论] 无缺陷——20 个 AEAD_API helper 全部有调用点；未知/FREE kind → 0
      （契约正确）；测试覆盖完整。
[判据] 公开 API 须有调用点与契约；未知输入须安全返回。
[实测] 20/20 有调用点；未知 kind 安全返回 0。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **All 20 `AEAD_API` helpers in `aead_common.h` have call sites; '
    '`aead_ctx_align`/`aead_ctx_bytes` return 0 for unknown or FREE kinds.** '
    'A public helper with no internal caller is not necessarily dead (it may '
    'be API surface), but a kind-indexed lookup must bounds-check and return '
    'a safe value rather than reading the table out of bounds (SP355, D-682).\n'
)
marker = "- **`aead_memxor` has no production caller (public API only), and its "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

