import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-668 扫描 if cmd; then ... fi; rc=$? 同型缺陷
[排查] SP340 修复后扫描 `scripts/**/*.sh` 的同型 rc 捕获缺陷。
[结论] 无缺陷——20 处 `rc=$?` 全部紧跟命令（无 `if`/`fi`/`local` 间隔）。
[判据] `$?` 捕获须紧跟命令；同型缺陷须全仓库扫描。
[实测] 20/20 正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A repo-wide sweep for the `if cmd; then ... fi; rc=$?` family found '
    'all 20 `rc=$?` sites correct (each immediately follows its command).** '
    'After fixing one instance of a status-capture bug, scan the whole '
    'tree for the same shape before declaring the class closed (SP341, D-668).\n'
)
marker = "- **`build-all.sh`'s `run_stage` used "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

