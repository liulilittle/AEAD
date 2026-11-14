import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-714 aead_memxor 定位与调用点/契约复核
[排查] SP386 同族候选——`aead_memxor`。
[结论] 无缺陷——`src/` 0 调用；测试 5 处（含自异或、NULL 组合）；
      `include/aead/aead_common.h:436` 公开 API（非死代码）。
[判据] 区分"src 无调用"与"死代码"——公开导出即 API 面。
[实测] 157 处引用全为文档/测试/构建镜像；src 仅定义。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP387 adds no new principle (already covered by existing memory bullets on
# aead_memxor public-API status). Skip appending to avoid redundancy.
print('memory.md unchanged (no new principle; existing bullets cover public-API status)')

