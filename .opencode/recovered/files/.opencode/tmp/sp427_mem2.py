import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-754 AEAD_*_TABLE 宏的条件编译行为审查
[排查] SP426 未验证项——各架构表宏在非对应架构下的值。
[结论] 无缺陷——SP4 各架构 `#if`/`#else NULL`；NEON 3 分支
      （counted/uncounted/NULL）。
[判据] 非对应架构的表宏须为 NULL（由 ops_for 回退 soft）。
[实测] 5 个 SP4 宏均有 #else NULL；NEON 3 分支完整。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP427 adds no new principle (arch table macros covered by SP426/SP364).
print('memory.md unchanged (no new principle; arch table macros covered by SP426/SP364)')

