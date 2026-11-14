import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-675 aead_pkcs7_unpad 的 len == 16/len > 16 边界审查
[排查] SP347 未验证项——`len == 16` 与 `len > 16` 边界。
[结论] 无缺陷——`stream_pad_ok` 用 `buf[len-i]`（相对末尾）；len=16/32/17
      全部正确。
[判据] PKCS#7 边界须覆盖 len==16 与 len>16；索引须相对末尾。
[实测] 接受/拒绝全部符合预期。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`stream_pad_ok` indexes `buf[len - i]`, not `block[16 - i]` — a '
    'simulator that anchors at the block start rejects valid multi-block '
    'pads.** When modelling a tail-anchored scan, verify the index base '
    'against the source before trusting a red result; the first simulation '
    'of `len=32, pad=4` wrongly rejected until the index was corrected '
    '(SP348, D-675).\n'
)
marker = "- **`aead_pkcs7_unpad`'s `len < 16` path zero-fills a 16-byte block, runs "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

