import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-725 aead_ranges_overlap 与 aead_partial_overlap 语义差异审查
[排查] SP397 未验证项——两个重叠判定 helper。
[结论] 无缺陷——`a==b` 一处差异（ranges 计重叠/partial 计合法原地）；
      320 组合穷举仅此差异；调用方用法一致。
[判据] 禁止原地的场景用 ranges（a==b 计重叠）；允许原地的用 partial。
[实测] 320 组合穷举仅 a==b 差异。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_ranges_overlap` treats exact pointer equality as overlap "
      "(used where in-place is forbidden, always guarded by `in != out`), "
      "while `aead_partial_overlap` treats it as legal in-place.** When two "
      "overlap helpers coexist, pin the exact-equality case explicitly and "
      "verify by exhaustive enumeration that the only difference is that "
      "case (SP398, D-725).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

