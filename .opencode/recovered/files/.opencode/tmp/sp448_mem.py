import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP448：`aead_memxor`/`partial_overlap`/`tag_equal`/`pkcs7_unpad`\n'
    '  语义——7/7 边界向量 + stream_pad_ok 无分支 + 短缓冲处理。**无缺陷**。\n'
    '  build/SP448-MEMXOR-OVERLAP-TAG-PKCS7.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP448 — memxor/partial_overlap/tag_equal/pkcs7_unpad 语义审查
**排查**：SP447 候选——memxor/overlap/tag/pkcs7 域。
**结论**：7/7 边界向量 + stream_pad_ok 无分支 + 短缓冲处理。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP448-MEMXOR-OVERLAP-TAG-PKCS7.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-775 memxor/partial_overlap/tag_equal/pkcs7_unpad 语义审查
[排查] SP447 候选——memxor/overlap/tag/pkcs7 域。
[结论] 无缺陷——7/7 边界向量 + stream_pad_ok 无分支 + 短缓冲处理。
[判据] 边界（首/尾/空/满）须正确；padding 校验须无分支。
[实测] partial_overlap 7/7 向量 OK；stream_pad_ok 掩码实现。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

