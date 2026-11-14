import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP441：`aead_hdr_*`/`aead_ctx_*` 域——sane 四重校验 + init 8 字段\n'
    '  一致；kind 19 项/state 5 项枚举对齐。**无缺陷**。\n'
    '  build/SP441-HDR-CTX-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP441 — aead_hdr_*/aead_ctx_* 域审查
**排查**：SP440 候选——hdr/ctx 域函数。
**结论**：sane 四重校验（kind/magic/abi/state）+ init 8 字段一致；
kind 19 项/state 5 项枚举对齐。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP441-HDR-CTX-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-768 aead_hdr_*/aead_ctx_* 域审查
[排查] SP440 候选——hdr/ctx 域函数。
[结论] 无缺陷——sane 四重校验（kind/magic/abi/state）+ init 8 字段一致；
      kind 19 项/state 5 项枚举对齐。
[判据] 写者（init）与读者（sane）须对同一字段达成一致校验。
[实测] magic/abi/kind/state 四重一致；READY=1 <= FINAL=4。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

