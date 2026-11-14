import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-599 逐行 .match() 漏检跨行 inline 声明（check-internal-comments.py）
[症状] `INLINE` 要求 `{` 在签名同一行，且门禁用 `INLINE.match(line)`
     （**逐行**）→ 56 个内部 inline 函数（39 个 `{` 在下一行 + 17 个签名
     跨行）**从未被检查**（`total: 20` 而非 `76`）。
[根因] 逐行字符串无法跨行；正则加 `re.M` 也不行——`match()` 锚定字符串
     起点，单行内无换行可跨。
[判据] ① 改用 `finditer(text)`（整文件）+ `start_line` 行号映射；
     ② 判据：`static inline void f(...)\\n{` 必须被计数。
[实测] 修复后 `total: 76`，暴露 21 个真实未覆盖函数。
[同族] D-597（DECL 的 `\\s+` 漏检 `*` 紧邻函数名）、D-583（MEMBERISH 漏短名）。

## D-600 家族回退不跳过 inline 函数体（SP271 规则的真实缺陷）
[症状] 补注释后仍剩 7 个未覆盖（`zip32`/`stz`/`sbox1-4`/`seed_s1_of_pre`）
     ——家族注释后的**第一个函数体**阻止了回退，使后续成员不被覆盖。
[根因] SP271 的回退只跳过 inline **起始行**与条件编译指令，不跳过
     inline **函数体**与空行。
[判据] ① 回退须跳过 inline 函数体（`body_extent()` 花括号匹配）；
     ② 回退须跳过空行（家族成员间的空行不是 section 边界）；
     ③ 判据：`#define` 仍须打断家族（SP269 的 151 误报陷阱）。
[实测] 真树 `no covering comment: 0`、PASS。
[同族] D-598（用 `\\s*` 替代 `\\s+` 会过度匹配）、D-595（31 个误报）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A per-line `.match()` loop cannot see a multi-line declaration.** '
    'Even with `re.M`, `match()` anchors at the string start, so a single '
    'line has no newline to cross. The gate reported 20 internal inline '
    'functions when the tree had 76: 39 with the brace on the next line '
    'and 17 with a wrapped parameter list were invisible. Switch to '
    '`finditer(text)` plus a line-number map (SP286, D-599).\n'
    '- **A family-run walk-back must skip function BODIES, not just the '
    'inline start lines.** Stopping at the first body made the comment above '
    'the first family member fail to cover the rest (7 real gaps in '
    'zip32/stz/sbox1-4/seed_s1_of_pre). Skip the body extent (brace match) '
    'and blank lines, but keep `#define`/`#include`/`#pragma` as section '
    'boundaries (SP286, D-600).\n'
)
marker = '- **A `\\s+` between return type and function name misses every'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

