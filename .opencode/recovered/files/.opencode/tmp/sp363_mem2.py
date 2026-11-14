import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-690 CPU 能力谓词覆盖审查（cpu_supports / pick_best / cpu_has）
[排查] SP362 同族——`aead_cpu_supports`/`aead_cpu_pick_best`/`aead_cpu_has`。
[结论] 无缺陷——`aead_cpu_supports` 12/12 覆盖（AUTO→default 0 正确）；
      `pick_best` 12 项顺序无遗漏/重复；`cpu_has` mask==0→1、否则全位检查；
      `available`/`compiled` 边界正确；测试覆盖完整。
[判据] 能力集→backend 谓词须覆盖全部非 AUTO backend；选择顺序须与枚举一致。
[实测] 12/12 覆盖；pick_best 12 项无遗漏/重复。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_cpu_supports` covers all 12 non-AUTO backends and `aead_cpu_pick_best` "
    "orders them GFNI→...→SOFT with no gaps; `aead_cpu_has(mask)` returns 1 for "
    "mask==0 and otherwise requires every bit.** AUTO is deliberately absent from "
    "both the predicate (default→0) and the pick order — it is a request value, "
    "never a latched context value. MIPS64 availability is decided by the compiled "
    "table, not the MSA capability bit, because qemu-mips64 does not report MSA "
    "(SP363, D-690).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

