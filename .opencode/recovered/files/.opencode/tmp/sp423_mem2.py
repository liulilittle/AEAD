import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-750 aead_init 的 CAS 状态机完整性审查
[排查] SP422 候选——`aead_init` 的状态机。
[结论] 无缺陷——UNINIT/BUSY/OK/FAIL；CAS 单次初始化 + 等待循环；
      `NOT_SUPPORTED` 回退 SOFT。
[判据] 状态机须有唯一初始化者；等待者须读终态；失败须显式态。
[实测] 4 状态 3 转换全覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_init` uses a 4-state machine (UNINIT=0/BUSY=1/OK=2/FAIL=3) "
      "with CAS(UNINIT->BUSY) as the single initialiser gate; a selftest "
      "that returns NOT_SUPPORTED falls back to SOFT rather than failing.** "
      "A library init state machine must publish the failure as a distinct "
      "terminal state (not silently retry), and a missing KAT table is not "
      "a library failure when SOFT always exists (SP423, D-750).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

