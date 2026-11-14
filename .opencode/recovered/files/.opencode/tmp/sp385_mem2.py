import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-712 aead_wipe128_t 定义与 ct_memcmp/tag_equal 常数时间性审查
[排查] SP384 同族——`aead_wipe128_t` + `ct_memcmp`/`tag_equal`。
[结论] 无缺陷——`__int128` 128 位批量类型；ct_memcmp 无条件 len 循环 +
      `|=` 累积 + `1u - is_zero` 极性；7/7 向量正确；tag_equal 委托 ct_memcmp。
[判据] 常数时间比较须无条件遍历全长度；极性须 0=相等；转换须处理 diff==0。
[实测] 7/7 向量正确；循环无提前 break。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_ct_memcmp` runs an unconditional `len`-iteration loop with "
      "`diff |= pa[i]^pb[i]` and returns `1u - ct_is_zero(diff)` (0 = equal); "
      "the `diff==0` boundary is correct in a 7-vector model.** A constant-time "
      "compare must not break early and must map the zero accumulator to "
      "\"equal\" — model the accumulator-to-return conversion at the boundary, "
      "because `1 - is_zero(0)` is the one input where the polarity flips "
      "(SP385, D-712).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

