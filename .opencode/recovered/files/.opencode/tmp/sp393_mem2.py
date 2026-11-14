import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-720 aead_wipe128_t 定义与用法确认
[排查] SP385/SP392 未验证项——`aead_wipe128_t`。
[结论] 无缺陷——`__SIZEOF_INT128__==16` 时 `__int128` 16 字节批量；
      `#else` 用 `uint64_t` 8 字节；头尾字节循环；非公开 API。
[判据] 宽存储路径须有对齐头/尾字节循环；类型可用性须条件编译。
[实测] 3 处引用均在 aead_core.c 内。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_wipe128_t` is defined only when `__SIZEOF_INT128__ == 16` and "
      "used for 16-byte aligned volatile stores; the `#else` path uses "
      "`uint64_t`, and both paths keep byte loops for the unaligned head and "
      "tail.** A wide-store wipe must gate the type on availability and "
      "preserve exact byte coverage at the boundaries (SP393, D-720).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

