import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-674 aead_pkcs7_unpad 的 len < 16 路径审查
[排查] `aead_pkcs7_unpad` 的入口边界（padding oracle 安全关键）。
[结论] 无缺陷——零填充 + 整块检查 + `pad > len` 拒绝（无下溢）；
      padding oracle 分析无泄露。
[判据] PKCS#7 解填充须分支无关；短缓冲须无下溢与 oracle。
[实测] `len=8,last=2/8` 拒绝；`len=1..15,last=1` 接受。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_pkcs7_unpad`\'s `len < 16` path zero-fills a 16-byte block, runs '
    '`stream_pad_ok` over the whole block, and rejects when `pad > len` — no '
    'underflow, no padding oracle.** The zero-fill makes the check branch-free '
    'over the real bytes while the `pad > len` guard prevents `len - pad` '
    'underflow. Analyze a short-buffer unpad by simulating the zero-fill and '
    'checking that every claimed pad byte is real data (SP347, D-674).\n'
)
marker = '- **`stream_ctr_inc` calls `aead_inc_be64(ctr + 8)` then, on overflow, '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

