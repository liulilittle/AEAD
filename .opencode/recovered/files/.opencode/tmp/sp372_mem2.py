import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-699 版本/ABI/能力位审查（aead_version.c）
[排查] SP371 同族——`aead_check_abi`/`aead_size_table_ok`/`aead_features`。
[结论] 无缺陷——18 ctx kind 大小表无遗漏/多余；ABI 检查三项（abi_version/
      hdr 大小/大小表）；13 能力位（12 无条件 + SIMD 条件）；测试覆盖完整。
[判据] 大小表须覆盖全部有 BYTES 宏的 ctx kind；能力位须覆盖头文件全部
       无条件定义的位；SIMD 须条件设置。
[实测] 18/18 覆盖；13/13 能力位；SIMD 条件设置。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_version.c` passes a full consistency audit: 18 ctx-kind size "
    "entries (FREE excluded, it has no BYTES macro), a three-part ABI check "
    "(abi_version, sizeof(aead_hdr), size table), and 13 feature bits with "
    "SIMD conditional on a real backend table.** A size table that omits a "
    "kind silently skips the layout check for it; a feature bit that is set "
    "unconditionally reports a capability the build may not have. Verify both "
    "by parsing the table and the bit list against the headers (SP372, D-699).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

