import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-693 aead_backend_selftest 覆盖与架构守卫审查
[排查] SP365 同族——`aead_backend_selftest` switch 覆盖 + 架构守卫。
[结论] 无缺陷——13/13 覆盖 + default；架构守卫与表宏一致（x86 5/ARM 1/SP4 5）；
      `selftest_all` 12 项顺序正确；`aead_init` CAS 单次初始化 + NOT_SUPPORTED
      回退 SOFT；测试覆盖完整。
[判据] selftest 须覆盖全部后端；架构守卫须与后端表宏一致；无 KAT 的后端
      须 NOT_SUPPORTED 而非 OK。
[实测] 13/13 覆盖；守卫一致；default 不误导 OK。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_selftest` covers all 13 backend cases with architecture "
    "guards matching the backend table macros (x86 5, ARM 1, SP4 5), and a "
    "default that returns NOT_SUPPORTED after checking availability — never a "
    "misleading OK.** A backend compiled in without vectors must fail loudly; "
    "the guard pattern (check available first, then dispatch to the arch "
    "selftest) is the same one the table macros use (SP366, D-693).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

