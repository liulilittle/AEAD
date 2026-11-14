import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-711 aead_secure_zero 循环边界与 volatile 写入审查
[排查] SP383 同族——三路径循环边界 + volatile 语义。
[结论] 无缺陷——三路径（128/64 位批量 + 字节收尾）；630 组合 0 违规
      （写入恒等于 len、全缓冲清零）；NULL 守卫；三类 volatile 写入；
      测试覆盖 core_secure_zero。
[判据] secure_zero 须对任意长度/对齐精确写 len 字节；写入须 volatile。
[实测] 630/630 组合精确；volatile 三类。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_secure_zero` uses three paths (128-bit or 64-bit bulk plus a "
      "byte tail) and a 630-case simulation confirms it writes exactly `len` "
      "bytes for every length/alignment combination, with all writes "
      "volatile.** A zeroise loop that over- or under-writes leaves key "
      "material resident or corrupts adjacent memory — verify by simulating "
      "the head/bulk/tail arithmetic across lengths and alignments, not by "
      "reading the loop (SP384, D-711).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

