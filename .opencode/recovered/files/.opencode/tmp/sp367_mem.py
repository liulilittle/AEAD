import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP367：`aead_cpu_get_info` 字段边界与 `aead_cpu_init` 幂等性审查——\n'
    '  10 次 copy 调用全部边界 OK（vendor 13/brand 49）；CPUID 解码正确；\n'
    '  `out==NULL`→NULL_PTR + memset 清零；`cpu_init` CAS 单次检测 + 无锁等待；\n'
    '  测试覆盖 `test_core_utils.c:712-720`。**无缺陷**。\n'
    '  build/SP367-CPU-GET-INFO-BOUNDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP367 — aead_cpu_get_info 字段边界与 aead_cpu_init 幂等性审查
**排查**：SP366 同族——`aead_cpu_get_info` CPUID 解码 + 缓冲区边界。
**结论**：10 次 copy 调用全部边界 OK（vendor 13/brand 49）；CPUID 解码正确；
`out==NULL`→NULL_PTR + memset 清零；`cpu_init` CAS 单次检测 + 无锁等待；
测试覆盖 `test_core_utils.c:712-720`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP367-CPU-GET-INFO-BOUNDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

