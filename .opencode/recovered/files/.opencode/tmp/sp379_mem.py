import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP379：`aead_hdr_init` 全字段初始化与 `aead_hdr_valid` 审查——\n'
    '  10/10 字段显式写入（magic=BASE^kind、abi、kind、state=READY、\n'
    '  flags/cipher/backend/rounds/key_len、reserved=0）；hdr_valid 三重校验；\n'
    '  间接测试覆盖。**无缺陷**。build/SP379-HDR-INIT-FIELDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP379 — aead_hdr_init 全字段初始化与 aead_hdr_valid 审查
**排查**：SP378 同族——`aead_hdr_init`/`aead_hdr_valid`。
**结论**：10/10 字段显式写入（magic=BASE^kind、abi、kind、state=READY、
flags/cipher/backend/rounds/key_len、reserved=0）；hdr_valid 三重校验
（NULL/magic/abi/kind）；间接测试覆盖。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP379-HDR-INIT-FIELDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

