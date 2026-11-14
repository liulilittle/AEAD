import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-692 aead_backend_resolve 决策表穷举审查
[排查] SP364 同族——`aead_backend_resolve` 分支优先级与不变式。
[结论] 无缺陷——576 组合 0 违规；分支优先级正确（NULL→init→poison→env
      →requested→force→best）；OK 时 out 永不为 AUTO/POISON、必在
      compiled∩available；错误路径 out 恒 NULL；测试覆盖报告通道。
[判据] 后端解析须穷举全部分支组合；错误路径不得写 out；不得 latch AUTO。
[实测] 576 组合 0 违规。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_resolve` passes a 576-case decision-table check with zero "
    "violations: OK never latches AUTO (or POISON unless armed), the chosen "
    "backend is always in compiled ∩ available, and error paths never write "
    "`out`.** The branch priority is NULL → init → poison → env → requested → "
    "force → best. A resolver that latches AUTO would silently make every "
    "context read the soft table while reporting otherwise — exhaustively "
    "enumerating the input combinations is what catches it (SP365, D-692).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

