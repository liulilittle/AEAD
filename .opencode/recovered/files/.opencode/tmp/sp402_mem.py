import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP402：`aead_cipher_name`/`aead_mode_name` 未知值路径——\n'
    '  cipher 6 cases 全覆盖、mode 16 cases 全覆盖；default→"unknown"\n'
    '  （never NULL）。**无缺陷**。build/SP402-CIPHER-MODE-NAME-UNKNOWN-PATH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP402 — aead_cipher_name / aead_mode_name 未知值路径审查
**排查**：SP401 候选——两个名称 helper 的枚举-开关对应与 default。
**结论**：cipher 6 cases 全覆盖、mode 16 cases 全覆盖；default→"unknown"
（never NULL）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP402-CIPHER-MODE-NAME-UNKNOWN-PATH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

