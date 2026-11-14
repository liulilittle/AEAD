import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-679 aead_ct_memcmp 的 NULL 处理与长度边界审查
[排查] SP349 未验证项——`aead_ct_memcmp` 的 NULL 处理与长度边界。
[结论] 无缺陷——`len==0` 先于 NULL 检查（不解引用）；`len` 公开 → 分支顺序
      无泄露；测试覆盖完整；`soft_core` PASS。
[判据] NULL+len>0 须不解引用；分支顺序不得依赖秘密数据。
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
    '- **`aead_ct_memcmp` checks `len == 0` before the NULL test, so NULL '
    'with len 0 returns 0 and NULL with len > 0 returns 1 without '
    'dereferencing; the branch order is safe because `len` (the tag length) '
    'is public.** A check order that depends only on a public parameter '
    'leaks nothing; a NULL guard must never dereference (SP352, D-679).\n'
)
marker = "- **`aead_secure_zero` survives `-O3`: disassembly shows 16 `movb $0x0` "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

