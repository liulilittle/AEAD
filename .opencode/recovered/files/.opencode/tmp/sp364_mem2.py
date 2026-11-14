import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-691 backend 表索引对齐与 GHASH 槽位审查
[排查] SP363 同族——`g_backend_tables` 索引对齐 + GHASH 槽位。
[结论] 无缺陷——x86-64 分支 13 项与枚举逐项对齐；x86 5 表 GHASH 全非 NULL
      （pclmul/vpclmul）；`provides_ghash` 边界正确；测试覆盖完整。
[判据] 后端表索引须与枚举对齐；NULL 槽位表示回退，非 NULL 须真实加速。
[实测] 13/13 对齐；x86 5/5 GHASH 非 NULL。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`g_backend_tables` has 13 entries aligned with the 13 `aead_backend` "
    "values, and every x86 table publishes a real GHASH kernel "
    "(pclmul for aesni/avx2/vaes, vpclmul for avx512/gfni).** AUTO and SOFT "
    "share `aead_soft_ops` (AUTO is never latched); the non-x86 slots are "
    "architecture macros that are NULL off-target. When a backend table is "
    "indexed by enum, verify the index alignment by parsing both and "
    "cross-checking — a transposed entry silently dispatches the wrong kernel "
    "(SP364, D-691).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

