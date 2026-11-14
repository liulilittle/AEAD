import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-680 aead_memxor 的 NULL 处理与重叠契约审查
[排查] SP352 同族——`aead_memxor` 的 NULL 处理与边界。
[结论] 无缺陷——NULL 先于循环（不解引用）；契约明确不重叠（调用方责任）；
      `soft_core` PASS。
[判据] 内存 helper 的 NULL 须不解引用；重叠限制须文档化。
[实测] 实现与测试均正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_memxor` guards NULL before the loop and its header states '
    '"dst and src must not overlap" — the forward loop is only correct for '
    'non-overlapping buffers.** A memory helper with an overlap restriction '
    'must state it in the public header; the implementation cannot make a '
    'forward XOR safe for partial overlap (SP353, D-680).\n'
)
marker = "- **`aead_ct_memcmp` checks `len == 0` before the NULL test, so NULL "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

