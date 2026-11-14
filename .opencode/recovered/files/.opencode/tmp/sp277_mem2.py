import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-578 幽灵宏静默跳过（check-doc-macro-values.py）
[症状] 文档内联头文件**不存在的宏名**（幽灵宏）→ `if name not in hdr:
     continue` **静默跳过**（旧输出 `3 of 4`——幽灵宏未计入）。
[根因] "文档提到的名字头文件没有"被当成"不属于本门禁范围"。
[判据] ① 文档内联的宏名必须在头文件中存在，否则 **FAIL** 并点名；
     ② 幽灵宏必须计入 `checked`（否则 `failures > checked`，计数不一致）；
     ③ 判据：幽灵宏夹具必须 FAIL 且计数一致。
[实测] 修法后幽灵宏 → rc=1 FAIL，计数 `1 of 1`。
[同族] D-571（空集静默跳过）、D-573（静默接受）、D-577（无分发器静默通过）。

## D-579 自测未断言计数，幽灵宏"不计入 checked"变异存活
[症状] SP277 自测初版断言 FAIL + 宏名 + `<not defined`，**未断言计数**
     → 变异 B（幽灵宏不计入 `checked`）**SURVIVED**。
[根因] 断言只查"是否 FAIL"，未查"计数是否一致"。
[判据] ① 自测必须断言 `failures of checked` 的**完整计数**（如 `1 of 1`）；
     ② 判据：计数变异必须被 KILL。
[实测] 收紧为 `1 of 1 inlined macro` 后变异 B **KILLED**。
[同族] D-572（断言前缀）、D-566（自测只打印不判退出码）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A doc that inlines a macro name the header does not define is a '
    'ghost: FAIL it, and count it.** `check-doc-macro-values.py` skipped any '
    'name absent from the headers, so a stale doc name survived silently and '
    'the reported `3 of 4` hid the fourth. Count ghosts in `checked` too, or '
    '`failures > checked` becomes possible (SP277, D-578).\n'
    '- **Assert the full `failures of checked` count, not just the verdict.** '
    'SP277\'s selftest checked FAIL + macro name + `<not defined` but not the '
    'count, so a mutant that dropped the ghost from `checked` survived. '
    'Matching `1 of 1 inlined macro` kills it (SP277, D-579).\n'
)
marker = '- **The same dispatcher regex must be shared'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

