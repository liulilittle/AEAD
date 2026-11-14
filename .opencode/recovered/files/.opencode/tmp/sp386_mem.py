import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP386：`aead_ct_is_zero_u32` 定义与全部调用方域确认——\n'
    '  `(v-1)>>31` 全域 0..255 扫描 0 违规；2 处外部调用（ct_memcmp 的\n'
    '  `diff`、pkcs7 的 `diff`）域均 0..0xFF（in-domain）；PKCS#7 逻辑正确。\n'
    '  **无缺陷**。build/SP386-CT-IS-ZERO-U32-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP386 — aead_ct_is_zero_u32 定义与全部调用方域确认
**排查**：SP385 未验证项——定义 + 调用方域。
**结论**：`(v-1)>>31` 全域 0..255 扫描 0 违规；2 处外部调用（ct_memcmp 的
`diff`、pkcs7 的 `diff`）域均 0..0xFF（in-domain）；PKCS#7 逻辑正确。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP386-CT-IS-ZERO-U32-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

