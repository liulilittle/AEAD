import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-636 变异测试须验证 ctest 层的红（非仅编译门）
[症状] SP308 的变异体被编译门拦截（`-Werror`，未使用 `v`），未验证 ctest 层的红。
[根因] 变异体未保留变量使用，触发 `-Werror`。
[判据] ① 变异体须可编译；② 改坏关键判定后 ctest 必须红。
[实测] 改为 `(void)v; return 0u;` 后 ctest rc=8（KILLED at test layer）。
[同族] D-635（变异体被编译门拦截）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A mutation must be verified at the TEST layer, not just the build.** '
    'Keep variables referenced (e.g. `(void)v;`) so `-Werror` does not mask '
    'the test-layer failure (SP309, D-636).\n'
)
marker = '- **When a mutation is stopped by the compiler (unused variable), that '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

