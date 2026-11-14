import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-549 函数式宏的变量移位必须有范围守卫——否则边界处是未定义行为且静默给错值
[症状] `AEAD_CCM_MAX_BYTES_FOR_L(L)` = `(~0ULL) >> (64 - 8L)`：
     L=2..8 正确，但 **L=0 → 移位 64、L=9 → 移位 -8**，均为 C 未定义行为；
     实测 gcc -O2 下 **L=9 静默返回 255**（调用方做缓冲区检查会严重低估）。
[根因] 宏对参数取值范围做了隐含假设（L ∈ 2..8），但未在公式里体现。
[判据] ① 函数式宏若用参数做**移位量**，必须守卫移位量在 `[0, 宽度-1]`；
     ② 越界值应折叠到一个**安全但明确**的结果（如 `UINT64_MAX` =
     "不比类型更紧的界"），而不是让 UB 决定；
     ③ 判据：对宏参数做边界值实测（L=0/1/2/8/9/10），看是否静默给错值。
[实测] 修复后 L=0/1/9/10 → UINT64_MAX；L=2..8 不变；ctest 124/124。
[同族] D-548（位置不当的死重）、D-532（合法数字仍可挂死）。

## D-550 门禁的"守卫检测"必须先剥掉被检测的运算符——否则运算符自己就是"守卫"
[症状] `check-macro-shifts.py` 的 `GUARD` 正则含 `>`，而移位 `>>` 里也有 `>`，
     于是**任何移位宏都被误判为"有守卫"**，无守卫的宏被放过。
[根因] 守卫检测与被检测对象共享词法元素。
[判据] ① 检测"是否存在比较/三元"时，必须先**移除移位运算符**
     （`re.sub(r'<<|>>', ' ', body)`）；② 判据：若守卫正则的字符集与
     被检测运算符的字符集有交集，必须先剥离后者。
[实测] 剥离后变异 B（移除剥离）KILLED。
[同族] D-520（正则陷阱）、D-538（参数名是噪声）。

## D-551 门禁里"只匹配变量"的正则会让下游过滤成为死代码——变异因此存活
[症状] `SHIFT` 正则只匹配**变量移位**（`[A-Za-z_(]...`），常量移位从不进入
     `var_shifts` 过滤 → 过滤是**死代码** → 变异 C（常量移位也报告）
     **SURVIVED**（门禁行为无变化）。
[根因] 正则把"需要过滤"与"需要报告"混为一谈。
[判据] ① 正则应匹配**全部候选**（常量+变量），过滤再挑选；
     ② 判据：若某分支的输入恒为空，该分支是死代码，必须让正则匹配全部。
[实测] 正则改为 `\d+[uUlL]*|[A-Za-z_(]...` 后变异 C KILLED。
[同族] D-541（夹具滞后）、D-542（崩溃冒充击杀）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A function-like macro that shifts by a parameter must guard the shift "
    "amount — otherwise the boundary is undefined behaviour and silently "
    "returns a wrong value.** `AEAD_CCM_MAX_BYTES_FOR_L(L)` = `(~0ULL) >> "
    "(64 - 8L)` is correct for L=2..8 (RFC 3610) but L=0 shifts by 64 and "
    "L=9 by -8; gcc -O2 silently returned **255** for L=9. Fold out-of-range "
    "values to a safe explicit result (`UINT64_MAX`, \"no tighter than the "
    "type\") and probe the boundaries (L=0/1/2/8/9/10) rather than trusting "
    "the in-range maths (SP266, D-549).\n"
    "- **A guard detector must strip the operator it is guarding against "
    "first — otherwise the operator itself looks like a guard.** The shift "
    "gate's `GUARD` regex included `>`, so every `>>` counted as a guard and "
    "unguarded macros passed. Remove `<<`/`>>` from the body before searching "
    "for comparisons/ternaries (SP266, D-550).\n"
    "- **A regex that matches only the interesting case makes the downstream "
    "filter dead code — and a mutant that should change it survives.** "
    "Matching only variable shifts meant constant shifts never reached the "
    "\"is it variable?\" filter, so the filter had no effect and the mutant "
    "that reported constant shifts too was invisible. Match ALL candidates "
    "(constant and variable) and let the filter do the selecting "
    "(SP266, D-551).\n"
)
marker = "- **When two gates reference each other's lists"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

