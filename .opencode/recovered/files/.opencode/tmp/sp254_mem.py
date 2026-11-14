import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP254：benchmark 参数解析健壮性——**发现三种失败模式**：'
    '`size=notanumber` 静默跑 **"0 bytes"** 再 `seal failed`；'
    '`size=-1` 被 `strtoul` 当成 `ULONG_MAX` → `std::length_error` **core dump**；'
    '`reps=notanumber` 静默兜底 31。'
    '**不是文档缺陷**（文档只写合法的 `65536 31`/`8192 31`），是 benchmark 自身接受崩溃性输入。'
    '**修法**：`tests/cxx/bench_cxx_overhead.cpp:122-150` 新增 `parse_positive()`'
    '（拒空串/前导 `-`/非数字后缀/0/多余参数），替换 `strtoul`/`strtol`；'
    '连带修 `%d`→`%lu`、`int r`→`std::size_t r`。'
    '**C0**：严格警告集零错误零警告；ctest（cxx）2/2 通过。'
    '**自测**：断言源码含守卫 + 严格编译 + 6 非法输入全 rc=2 点名 + 合法值 rc=0 + 无崩溃。'
    '**变异 2/2 KILLED**（删 `-` 守卫；恢复旧代码被编译断言抓住）。'
    'build/SP254-BENCH-ARGPARSE-CRASH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP254 — benchmark 参数解析：`-1` 崩溃、`notanumber` 静默跑 0 字节
**发现**：`bench_cxx_overhead.cpp` 用 `strtoul`/`strtol` 无校验——
`size=notanumber`/`0` 静默跑 "0 bytes" 再 `seal failed`；
`size=-1` 被 `strtoul` 当成 `ULONG_MAX` → `std::length_error` **core dump**（rc=134）。
`reps` 有 `>0 ?: 31` 兜底（静默但不崩），`size` **完全无兜底**。
**定性**：文档只写合法值（`65536 31`/`8192 31`，实测 rc=0），
**不是文档缺陷**，是 benchmark 接受崩溃性输入。
**修法**：`tests/cxx/bench_cxx_overhead.cpp:122-150` 新增 `parse_positive()`
（拒空串/前导 `-`/非数字后缀/0/多余参数）；连带修 `%d`→`%lu`、`int r`→`std::size_t r`。
**C0**：`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion
-Wcast-align` 零错误零警告；ctest（cxx）2/2 通过。
**实测**：6 个非法输入全部 rc=2 且点名参数（`size`/`reps`），`-1` 不再崩溃；
合法值与无参数默认全部 rc=0。
**自测**：断言源码含守卫 + **严格编译真实源码**（链接 libaead.a）+
6 非法输入全 rc=2 + 合法值 rc=0 + **任何非法输入不崩溃**。
**变异 2/2 KILLED**：A（删前导 `-` 守卫）→ `does not reject a leading minus`；
B（恢复旧 `strtoul` 代码）→ **被编译断言抓住**（旧代码在新类型下触发 `-Werror`）。
报告 `build/SP254-BENCH-ARGPARSE-CRASH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

