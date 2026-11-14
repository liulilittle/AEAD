import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-671 aead_ct_is_zero_u32 域外行为与注释一致性
[排查] `aead_ct_is_zero_u32` 的实现与注释一致性。
[发现] `(v-1)>>31` 对 `v ≥ 2^31` 错误返回 1；但 3 处调用全部传字节 OR
      （域 `0..0xFF`，不可达）；注释未声明域限制。
[修复] 注释声明域限制（`v ∈ 0..0x7FFFFFFF`）。
[验证] 构建零错误零警告；21/21 门禁 PASS。
[判据] 常量时间 helper 的注释须声明域限制；域外行为须不可达。
[实测] 3/3 调用方域 0..0xFF；注释已声明。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_ct_is_zero_u32(v) = (v-1) >> 31 & 1` is only correct for '
    '`v` with bit 31 clear; for `v >= 2^31` it wrongly reports zero.** All '
    'three callers pass a byte-wise OR of XORs (domain 0..0xFF), so the '
    'restriction holds, but the comment now states it. When a helper\'s '
    'correctness depends on the input domain, document the domain at the '
    'definition, not just at the call sites (SP344, D-671).\n'
)
marker = '- **58 `VAR=$(... | ...)` assignments exist; '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

