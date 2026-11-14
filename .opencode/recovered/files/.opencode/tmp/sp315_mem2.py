import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-642 aead_tag_equal 包装层极性反转验证
[症状] `aead_tag_equal` 极性反转（伪造接受）验证。
[判据] ① 极性反转须被测试拦截；② 判据：错误 tag 须被拒绝。
[实测] ctest rc=8（KILLED）；AEAD open() 测试拦截。
[同族] D-641（aead_ct_memcmp 极性反转）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_tag_equal` polarity reversal is killed by AEAD open() '
    'tests** (rc=8). The wrapper inherits the polarity contract from '
    '`aead_ct_memcmp`; inverting it would accept forgeries (SP315, D-642).\n'
)
marker = '- **Polarity reversal (`1u - f(v)` -> `f(v)`) is killed by '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

