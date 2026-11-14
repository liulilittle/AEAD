import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP443：`aead_atomic_*` 域——load/store/cas 三原语 GNU/MSVC/plain\n'
    '  三路径语义正确；5 文件调用（23/18/7）。**无缺陷**。\n'
    '  build/SP443-ATOMIC-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP443 — aead_atomic_* 域审查
**排查**：SP442 候选——atomic 域函数。
**结论**：load/store/cas 三原语 GNU/MSVC/plain 三路径语义正确；
5 文件调用（load 23/store 18/cas 7）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP443-ATOMIC-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-770 aead_atomic_* 域审查
[排查] SP442 候选——atomic 域函数。
[结论] 无缺陷——load/store/cas 三原语 GNU/MSVC/plain 三路径语义正确；
      5 文件调用（load 23/store 18/cas 7）。
[判据] 内存序须匹配调用方需求；CAS 返回须与文档一致。
[实测] GNU ACQUIRE/RELEASE/ACQ_REL；MSVC 全屏障；plain 单线程。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

