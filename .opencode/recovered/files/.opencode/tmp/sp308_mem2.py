import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-635 功能性验证（C 代码构建 + ctest + 变异测试）
[排查] 前序排查已穷尽门禁脚本的重复知识与扫描范围问题，转向功能性验证。
[验证] `cmake --build` rc=0；`ctest` 124/124 全过。
[变异] 改坏 `aead_ct_is_zero_u32`（`src/core/aead_internal.h`）→ 编译门拦截
     （`-Werror`，未使用 `v`）→ KILLED；恢复后 124/124 全过。
[判据] 改坏关键判定后测试必须全红；恢复后必须全绿。
[实测] 变异体被编译门拦截（KILLED）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **When a mutation is stopped by the compiler (unused variable), that '
    'still counts as KILLED.** The build gate is the first line of defence; '
    'a mutant that cannot compile cannot ship (SP308, D-635).\n'
)
marker = '- **A CTest entry that compiles snippets must also RUN them.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

