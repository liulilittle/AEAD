import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-704 aead_key_dbl GF(2^128) 乘法与调用顺序审查
[排查] SP376 同族——`aead_key_dbl` 实现 + 调用顺序。
[结论] 无缺陷——实现与 SP 8000-38B 一致（msb/mask/左移进位/条件 0x87）；
      4/4 参考向量通过；调用顺序 L*=dbl(H)、L$=dbl(L*) 正确。
[判据] GF(2^128) 倍增须按 SP 8000-38B；调用顺序须 L*=dbl(H)、L$=dbl(L*)。
[实测] 4/4 向量通过；顺序正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_dbl` implements GF(2^128) doubling exactly per SP 8000-38B "
      "(msb from in[0]>>7, mask=0u-msb, left-shift with carry, conditional "
      "0x87) and passes 4 independent reference vectors.** When verifying a "
      "field-multiplication primitive, write the reference in a second "
      "language and test edge inputs (all-zero, MSB-only, all-ones, single "
      "bit) — a wrong reduction constant or a missing carry is invisible in "
      "normal use (SP377, D-704).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

