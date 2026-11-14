import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-713 aead_ct_is_zero_u32 定义与全部调用方域确认
[排查] SP385 未验证项——定义 + 调用方域。
[结论] 无缺陷——`(v-1)>>31` 全域 0..255 扫描 0 违规；2 处外部调用
      （ct_memcmp 的 `diff`、pkcs7 的 `diff`）域均 0..0xFF（in-domain）；
      PKCS#7 逻辑正确。
[判据] `(v-1)>>31` 型零判定仅对 0..0xFF 域正确；调用方须全在域内。
[实测] 0..255 全域 0 违规；2/2 调用 in-domain。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_ct_is_zero_u32(v) = (v-1u)>>31 & 1` is correct only for "
      "v in 0..0xFF, and both call sites (ct_memcmp's `diff`, pkcs7's `diff`) "
      "pass byte-derived values in that domain.** A `(v-1)>>31` zero test "
      "looks like it works for any uint32, but for v >= 2^31 it returns 1 "
      "for v==0-like inputs — before trusting it, scan the full domain and "
      "confirm every caller's accumulator is built from byte operations "
      "(SP386, D-713).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

