import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP445：`aead_cpu_detect` 平台分支——9 分支 + default；\n'
    '  8 宏 8 函数全在；`AEAD_CPU_ARCH_ARM` 分支不可达（死代码，非功能缺陷）。\n'
    '  build/SP445-CPU-DETECT-PLATFORM.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP445 — aead_cpu_detect 平台分支审查
**排查**：SP444 候选——CPU 检测平台分支。
**结论**：9 分支 + default；8 宏 8 函数全在；AEAD_CPU_ARCH_ARM 分支
不可达（死代码，非功能缺陷）。**无功能缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP445-CPU-DETECT-PLATFORM.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-772 aead_cpu_detect 平台分支审查
[排查] SP444 候选——CPU 检测平台分支。
[结论] 无功能缺陷——9 分支 + default；8 宏 8 函数全在；
      AEAD_CPU_ARCH_ARM 分支不可达（死代码）。
[判据] 每个架构分支须有对应 detect 函数；宏与分支条件须一致。
[实测] 8 detect 函数全 FOUND；ARM 分支 4 不可达。
[注意] ARM 宏在 aarch64/arm32 两处定义，分支 2/3 已覆盖，分支 4 冗余。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

