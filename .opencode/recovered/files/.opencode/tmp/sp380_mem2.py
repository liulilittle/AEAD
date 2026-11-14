import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-707 19 处 aead_hdr_init 调用点 kind 一致性核对
[排查] SP379 未验证项——逐调用点核对 kind 与上下文类型。
[结论] 无缺陷——19/19 与上下文类型一致（CCM/CCP/EAX/GCM/OCB/SIV/KEY/
      CHACHA20/POLY1305/CMAC/GHASH/POLYVAL/STREAM/XTS/SHA256/HMAC/HKDF）；
      无错配。
[判据] 上下文头初始化的 kind 须与上下文类型一致，否则 magic 绑定错乱。
[实测] 19/19 一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **All 19 `aead_hdr_init` call sites pass a kind matching the context "
      "type they initialise (CCM/CCP/EAX/GCM/OCB/SIV/KEY/CHACHA20/POLY1305/"
      "CMAC/GHASH/POLYVAL/STREAM/XTS/SHA256/HMAC/HKDF).** The magic is "
      "BASE^kind, so a wrong kind at one call site makes every later "
      "`hdr_valid` reject the context — verify the kind at each site, not just "
      "the header layout (SP380, D-707).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

