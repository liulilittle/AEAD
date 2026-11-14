import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-752 aead_name_eq 实现审查
[排查] SP424 未验证项——`aead_name_eq` 的大小写不敏感语义。
[结论] 无缺陷——大小写不敏感逐字符 + 长度相等；14/14 向量正确；前缀安全。
[判据] 名称匹配须大小写不敏感且不得前缀匹配。
[实测] 14/14 向量正确；`aes` vs `aesni` → 0。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_name_eq` folds A-Z to a-z per character and requires both "
      "strings to end together (length equality), so `aes` does not match "
      "`aesni`.** A name comparator must be case-insensitive *and* "
      "length-exact — a prefix match would let a short alias silently "
      "shadow a longer backend name in the parse table (SP425, D-752).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

