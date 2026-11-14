import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-641 极性反转变异验证（1u - f(v) → f(v)）
[症状] 极性反转变异（相等报 1，不等报 0）验证。
[判据] ① 极性反转须被测试拦截；② 判据：相等缓冲区须返回 0。
[实测] ctest rc=8（KILLED）；`core_ct_memcmp_polarity` 拦截。
[同族] D-640（& 2u 非等价变异）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Polarity reversal (`1u - f(v)` -> `f(v)`) is killed by '
    '`core_ct_memcmp_polarity`** (rc=8). The polarity test is load-bearing: '
    'it is the only guard against a mechanical substitution that would turn '
    'a comparison into a forgery acceptance (SP314, D-641).\n'
)
marker = '- **`& 1u` -> `& 2u` is a NON-equivalent mutation of '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

