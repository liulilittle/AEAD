import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-694 aead_cpu_get_info 字段边界与 aead_cpu_init 幂等性审查
[排查] SP366 同族——`aead_cpu_get_info` CPUID 解码 + 缓冲区边界。
[结论] 无缺陷——10 次 copy 调用全部边界 OK（vendor 13/brand 49）；
      CPUID 解码正确；`out==NULL`→NULL_PTR + memset 清零；
      `cpu_init` CAS 单次检测 + 无锁等待；测试覆盖完整。
[判据] 固定大小字段须逐次检查 off < size 且 n <= size-off；未填充字段须清零。
[实测] 10/10 copy 边界 OK；memset 清零；NULL 拒绝。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_cpu_get_info` passes a 10-call buffer-bound audit: every "
    "`aead_copy_cstr` into `vendor[13]`/`brand[49]` satisfies off < size and "
    "n <= size-off, the brand `memcpy` writes 48 bytes into 49, and `memset` "
    "zeroes the struct before filling.** When copying into fixed-size char "
    "arrays, check each call's offset and length against the remaining "
    "capacity — a 4-byte copy at offset 8 of a 13-byte field is fine, but "
    "the same copy at offset 12 is not (SP367, D-694).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

