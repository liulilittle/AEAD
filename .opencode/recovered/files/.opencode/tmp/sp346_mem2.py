import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-673 aead_internal.h helper 域/溢出行为审查
[排查] SP344 同族延伸——`aead_internal.h` 其他 helper。
[结论] 无缺陷——`aead_bswap64`（无条件）/`load/store`（条件 swap）/
      `inc_be32/64`（溢出检查）/`stream_ctr_inc`（128 位进位）全部正确。
[判据] helper 的域限制与溢出行为须与调用方语义一致。
[实测] 全部正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`stream_ctr_inc` calls `aead_inc_be64(ctr + 8)` then, on overflow, '
    '`aead_inc_be64(ctr)` — two increments, deliberately: the first bumps the '
    'high 64 bits and reports the carry, the second bumps the low 64 bits as '
    'the 128-bit counter propagates.** A double call that looks like a bug is '
    'the carry path; verify the field offsets (`ctr` vs `ctr + 8`) before '
    'flagging it (SP346, D-673).\n'
)
marker = '- **`aead_ct_eq_u8` in `src/core/aead_internal.h` is dead code: '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

