import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-701 aead_ctx_bytes / aead_ctx_align 表索引边界审查
[排查] SP373 同族——`aead_ctx_bytes`/`aead_ctx_align` 表边界。
[结论] 无缺陷——19 项与 AEAD_CTX_KIND_COUNT 逐项对齐；18 BYTES 宏全 ≤ 65535
      （0 溢出）；bytes 守卫 k>=COUNT→0；align 守卫 FREE/COUNT→0、否则 64；
      测试覆盖 `test_core_utils.c:412-451`。
[判据] 大小表须与枚举定长对齐；表项类型须容纳最大 BYTES 宏；越界须返回 0。
[实测] 19/19 对齐；0 溢出；守卫完整。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_ctx_bytes_table` has exactly `AEAD_CTX_KIND_COUNT` entries, all "
    "BYTES macros fit in uint16_t (max 896), and both `aead_ctx_bytes` and "
    "`aead_ctx_align` guard out-of-range kinds to 0.** A size table indexed by "
    "an enum must be checked for entry count, value fit in the element type, "
    "and a bounds guard — a missing entry or a truncated value silently "
    "reports the wrong context size (SP374, D-701).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

