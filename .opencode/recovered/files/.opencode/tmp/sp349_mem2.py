import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-676 aead_tag_equal 调用方极性审查
[排查] SP348 候选——`aead_tag_equal` 所有调用方的极性约定。
[结论] 无缺陷——9 处调用全部 `!= 0` 拒绝（契约 0=相等，1=不同）；参数对称。
[判据] 比较 helper 的极性契约须在所有调用方一致；反向即伪造接受。
[实测] 9/9 一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **All nine `aead_tag_equal` call sites reject on `!= 0`, matching the '
    'memcmp polarity (0 = equal); the function is symmetric, so argument '
    'order is irrelevant.** A comparison helper\'s polarity contract is only '
    'as safe as its call sites: audit every caller for the inverted '
    'condition, not just the helper itself (SP349, D-676).\n'
)
marker = '- **`stream_pad_ok` indexes `buf[len - i]`, not `block[16 - i]` '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

