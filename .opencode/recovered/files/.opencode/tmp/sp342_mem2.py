import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-669 扫描管道后 $?/PIPESTATUS 缺陷
[排查] SP341 候选——`scripts/**/*.sh` 中管道后 `$?`/`PIPESTATUS`。
[结论] 无缺陷——3 处命中全部正确使用 `PIPESTATUS[0]`（perf-floor-gate
      ×2、qemu-cross-suite ×1）；无管道分支用 `$?`（正确）。
[判据] 管道后须用 `PIPESTATUS[0]` 捕获被测命令状态；无管道用 `$?`。
[实测] 3/3 正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **All three pipeline-then-status sites use `PIPESTATUS[0]` correctly '
    '(`perf-floor-gate.sh:584`, `:728`, `qemu-cross-suite.sh:231`); the '
    'no-pipeline `else` branch uses `$?`.** A pipeline makes `$?` the last '
    'command\'s status (usually `tee`, always 0), so a captured `$?` after '
    'a pipe silently masks failures. Sweep both families together when '
    'auditing status capture (SP342, D-669).\n'
)
marker = '- **A repo-wide sweep for the `if cmd; then ... fi; rc=$?` family '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

