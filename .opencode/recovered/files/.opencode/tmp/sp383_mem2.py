import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-710 35+ clear 函数逐类型覆盖核对
[排查] SP382 未验证项——每个非 FREE ctx kind 是否有对应 clear 函数。
[结论] 无缺陷——18/18 非 FREE kind 有对应 clear 函数（KEY/SIV/STREAM/
      XTS/CMAC/GHASH/POLYVAL/CHACHA20/POLY1305/SHA256/HMAC/HKDF/
      GCM/CCM/EAX/OCB/CCP/ANY）。
[判据] 每个上下文类型须有 clear 路径，否则密钥材料残留。
[实测] 18/18 覆盖；46 个 clear 函数。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **All 18 non-FREE ctx kinds have a matching clear function (KEY, "
      "SIV_KEY, STREAM, XTS, CMAC, GHASH, POLYVAL, CHACHA20, POLY1305, "
      "SHA256, HMAC_SHA256, HKDF_SHA256, GCM/CCM/EAX/OCB/CCP_STREAM, "
      "ANY_STREAM), 46 clear functions in total.** When auditing key-material "
      "hygiene, map every context kind to its clear path by name convention "
      "and confirm existence — a context type with no clear function leaves "
      "key material resident after use (SP383, D-710).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

