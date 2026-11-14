import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-715 aead_pkcs7_unpad 的 len==0 / len<16 路径审查
[排查] SP387 同族候选——`aead_pkcs7_unpad` 短缓冲区路径。
[结论] 无缺陷——`len==0`→AUTH_FAILED（不解引用）；`len<16`→零填充块 +
      `pad>len` 拒绝 + secure_zero；9/9 向量正确；常数时间性保持。
[判据] 短块须按整块语义验证且拒绝 pad>len；零填充使分支与内容无关。
[实测] 9/9 向量正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **For `len < 16`, `aead_pkcs7_unpad` zero-fills a 16-byte block, "
      "validates it as a whole block, then rejects when `pad > len` — this "
      "keeps the pad check branch-free with respect to padding contents.** "
      "A short-buffer pad check must not early-reject on length alone; "
      "validate the implied whole block, then bound the claimed pad by the "
      "actual length (SP388, D-715).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

