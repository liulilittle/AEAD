import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-678 反汇编验证 aead_secure_zero 的 volatile 写
[排查] SP350 未验证项——`volatile` 写未被 `-O3` 消除。
[结论] 无缺陷——16 处 `movb $0x0` + 3 处 `movaps`（pxor 零）全部保留；
      字节粒度精确（偏移 0x0..0xd）。
[判据] 安全擦除的 volatile 写须在优化后保留；字节粒度须精确。
[实测] 反汇编确认写全部保留。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_secure_zero` survives `-O3`: disassembly shows 16 `movb $0x0` '
    'plus 3 `movaps` of a `pxor`-zeroed vector, all retained.** A secure '
    'wipe is only real if the stores survive optimisation; verify with '
    '`objdump -d` on the release object rather than trusting the `volatile` '
    'keyword (SP351, D-678).\n'
)
marker = "- **`aead_secure_zero` uses a `volatile` pointer with 128/64-bit bulk "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

