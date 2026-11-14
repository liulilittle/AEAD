import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-525 strtoul 的前导 `-` 会被当成 ULONG_MAX——不是"负数被拒绝"，是崩溃
[症状] `bench_cxx_overhead -1 3` → `strtoul("-1")` 返回 `ULONG_MAX` →
     `std::vector` 分配抛 `std::length_error` → **core dump**（rc=134）。
     而 `notanumber`/`0` 被当成 0，静默跑 "0 bytes" 再 `seal failed`。
[根因] `strtoul`/`strtol` **不拒绝**前导 `-`（按 C 标准回绕），
     也不拒绝非数字后缀（`end` 指针未检查）；`size` 路径**完全没有兜底**。
[判据] ① 用 `strtoul` 解析**尺寸/计数**参数时，必须**显式拒绝前导 `-`**，
     并检查 `end` 指针指向 `'\0'`；② 要求正整数时，`0` 也必须拒绝；
     ③ 判据：对每个数值参数，用 `-1`/`0`/非数字/带后缀/空串各跑一次，
     确认 rc≠0 且**不崩溃**（输出不含 `terminate`/`Aborted`）；
     ④ 与"静默兜底"的区别：兜底（`reps > 0 ?: 31`）不崩但**假标签**，
     无兜底（`size`）会**崩**——两者都要修，修法不同。
[实测] 加 `parse_positive()` 后 6 个非法输入全部 rc=2 点名参数，`-1` 不再崩溃。
[同族] D-523（静默兜底+假标签）、D-521（晚失败）。

## D-526 类型变更是防护：旧代码在新类型下触发 -Werror，变异被编译断言抓住
[症状] 变异 B（把 `parse_positive` 恢复成原始 `strtoul`/`strtol` 代码）
     在自测下**没有**被行为断言抓住，而是被**编译断言**抓住——
     旧代码用 `%d` 打印 `unsigned long`、用 `int` 比较 `size_t`，
     在 `-Werror=format`/`-Werror=sign-compare` 下编译失败。
[根因] 自测包含"用项目严格警告集编译"这一步，类型不一致会直接编译失败。
[判据] ① 自测应包含**编译**步骤（尤其对有 `-Werror` 的项目）——
     编译失败本身就是一种变异检测；② 判据：变异若引入类型不一致，
     会被编译断言捕获，这比行为断言**更早**、更可靠；
     ③ 记录变异的**实际失效路径**（此处是编译，不是行为），
     避免误判"变异未被检测"。
[实测] 变异 B → `the benchmark must compile with zero warnings`（selftest rc=1）。
[同族] D-519（变异冗余）、D-522（夹具输入）、D-524（副本测不到真实变异）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`strtoul` does not reject a leading `-` — it wraps to ULONG_MAX and crashes.** "
    "`bench_cxx_overhead -1 3` passed `-1` through `strtoul`, got `ULONG_MAX`, and aborted "
    "with `std::length_error` from the vector allocation (core dump, rc=134). Meanwhile "
    "`notanumber`/`0` parsed as 0 and silently ran \"0 bytes\". When parsing a size or count, "
    "explicitly reject a leading `-`, check that `end` points at `'\\0'`, and reject 0. For "
    "every numeric parameter, run `-1`, `0`, non-numeric, trailing-garbage and empty inputs "
    "and confirm rc != 0 with no crash (SP254, D-525).\n"
    "- **A type change is itself a guard: a mutant that restores old code can be caught by "
    "the compile assertion.** Reverting `parse_positive` to the original `strtoul`/`strtol` "
    "code was not caught by a behavioural check — it failed to compile, because the old `%d` "
    "format and `int`-vs-`size_t` comparison now trip `-Werror=format` and "
    "`-Werror=sign-compare`. Keep a strict-warnings compile step in the selftest; note which "
    "path actually killed each mutant (here, compilation, not behaviour) (SP254, D-526).\n"
)
marker = "- **A silent fallback plus a printed label is worse than a late failure.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

