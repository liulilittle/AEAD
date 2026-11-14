import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP455：HMAC-SHA256/HKDF-SHA256 封装层审查——全库零命中，\n'
    '  src/soft/ 仅有 sha256_soft.c 原语，未实现 HMAC/HKDF。**非缺陷**。\n'
    '  build/SP455-HMAC-HKDF-ABSENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP455 — HMAC-SHA256/HKDF-SHA256 封装层审查
**排查**：SP454 候选——检查软后端 HMAC/HKDF 封装层。
**结论**：全库 `aead_hmac_*`/`aead_hkdf_*`/`hmac`/`hkdf` 零命中；
`src/soft/` 仅 `sha256_soft.c` 原语，未实现 HMAC/HKDF。**非缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP455-HMAC-HKDF-ABSENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-782 HMAC-SHA256/HKDF-SHA256 封装层审查
[排查] SP454 候选——检查软后端 HMAC/HKDF 封装层。
[结论] 非缺陷——全库零命中；src/soft/ 仅 sha256_soft.c 原语，
      未实现 HMAC/HKDF；代码库仅承诺原始 SHA-256 压缩原语。
[判据] 未实现即非缺陷，除非需求明确要求；若追加须按
      FIPS 198-1/RFC 5869 独立向量验证。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

