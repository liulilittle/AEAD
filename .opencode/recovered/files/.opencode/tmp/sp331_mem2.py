import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-658 修复 check_kat_coverage.sh 孤儿门禁
[排查] SP330 发现的两个缺陷：阶段 1 误报 + 未接入门禁集。
[修复] 阶段 1 重写（区分 verify_kats 目标与独立测试覆盖）；接入
      `check-doc-gates.sh`（18 门禁）。
[验证] 变异测试 KILLED（删除 `test_camellia.c` KAT 循环 → rc=1；恢复 → rc=0）；
      18 门禁 PASS；ctest rc=0。
[判据] KAT 覆盖门禁须区分 verify_kats 与独立测试；门禁须接入门禁集。
[实测] 修复后门禁生效且变异可检测。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`check_kat_coverage.sh` now distinguishes verify_kats targets from '
    'independently-tested KATs and is wired into `check-doc-gates.sh` (18 '
    'gates).** A KAT header not included by `verify_kats.c` is checked against '
    '`tests/**/*.c` for a matching `i < *_COUNT` loop (excluding `.opencode/` '
    'and `build*` copies); camellia is covered by `test_camellia.c:57-62`. '
    'Mutation: removing that loop flips the gate to rc=1 (SP331, D-658).\n'
)
marker = '- **`check_kat_coverage.sh` rc=1 is a false positive: `kat_camellia.h` '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

