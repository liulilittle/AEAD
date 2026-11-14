import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-747 aead_backend_announce 副作用与 aead_cpu_init CAS 并发审查
[排查] SP419 候选——announce 副作用与 init 并发。
[结论] 无缺陷——announce 仅 REPORT（发布构建 no-op）；CAS 单次初始化 +
      有界 yield 等待。
[判据] 报告通道须发布构建 no-op；初始化须 CAS 单次 + 等待者可见终态。
[实测] 6 处调用；CAS+READY 门控完整。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_announce` has no side effect in a shipped build "
      "(`AEAD_BACKEND_REPORT` expands to `((void)0)`), and `aead_cpu_init` "
      "uses a CAS(UNINIT->BUSY) single-initialiser with a bounded yield "
      "wait loop for the other threads.** A report hook must be inert in "
      "release builds (otherwise `-Werror` on the unused parameter), and a "
      "one-time init must gate every shared store behind the READY state "
      "(SP420, D-747).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

