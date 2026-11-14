import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-643 TLS/AEAD tag 比较路径排查（无缺陷）
[排查] `aead_tag_equal` 被 9 个 AEAD 模式共用（aegis/ascon/ccm/ccp/eax/gcm/
     gcm_siv/ocb/siv），非 TLS 专用。
[结论] 所有模式共用极性契约；SP315 极性反转已被拦截。无缺陷。
[判据] tag 比较须共用单一实现（禁止各模式独立实现）。
[实测] 124/124 ctest 全过。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_tag_equal` is shared by 9 AEAD modes, not TLS-specific.** '
    'A single polarity contract covers all tag verification; do not assume '
    'TLS has a separate comparison (SP316, D-643).\n'
)
marker = '- **`aead_tag_equal` polarity reversal is killed by AEAD open() '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

