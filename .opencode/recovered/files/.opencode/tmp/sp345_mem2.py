import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-672 aead_ct_eq_u8 死代码发现
[排查] SP344 未验证项——`aead_ct_eq_u8` 的调用方域。
[结论] `aead_ct_eq_u8` 无调用方（src/tests/bench/include 全无引用，非公开
      API）；`aead_bswap64` 非死代码（同文件 4 处调用）。
[判据] 内部 helper 无调用方且非公开 API 即为死代码；删除须用户许可。
[实测] 1 个死代码（aead_ct_eq_u8）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_ct_eq_u8` in `src/core/aead_internal.h` is dead code: no '
    'caller in `src/`, `tests/`, `bench/` or `include/`, and it is not a '
    'public API.** Before deleting an unused helper, grep the whole tree '
    'excluding the definition file itself — a scan that includes the '
    'defining header reports every helper as used (`aead_bswap64` is called '
    '4x inside that same file) (SP345, D-672).\n'
)
marker = '- **`aead_ct_is_zero_u32(v) = (v-1) >> 31 & 1` is only correct for '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

