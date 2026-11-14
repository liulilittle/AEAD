import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-719 aead_ctx_bytes / aead_ctx_align 调用方覆盖审查
[排查] SP391 同族候选——两个 ctx 元数据 helper。
[结论] 无缺陷——bytes 2 处（含 `aead_version.c:69` 自检）；align 公开 API
      （`include/aead/aead_common.h:450`）+ 测试 3 处。
[判据] "src 无调用"须区分公开 API 与死代码。
[实测] align 为 AEAD_API 导出 + 测试覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP392 adds no new principle (ctx_bytes/align covered by SP374).
print('memory.md unchanged (no new principle; ctx_bytes/align covered by SP374)')

