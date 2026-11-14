import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-667 修复 build-all.sh 的 run_stage rc 捕获缺陷
[排查] `build-all.sh` 的 `run_stage` 实现。
[缺陷] `if "$@"; then ... fi` 后 `rc=$?` 捕获的是 if 语句状态（恒 0）而非
      命令状态 → 失败阶段报告 `rc=0` 且 `exit 0`（失败构建看起来是绿的）。
[修复] `"$@"` 后立即 `rc=$?`，再判 `rc`。
[验证] A/B 测试（buggy `FAILED (rc=0)` vs fixed `FAILED (rc=7)`）；
      `bash -n` OK；`--help` rc=0。
[判据] `$?` 须在无任何其它命令（含 `if`/`local`）之前捕获。
[实测] 修复后失败阶段正确报告 rc 并退出非零。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`build-all.sh`'s `run_stage` used `if \"$@\"; then ... fi` followed by "
    "`rc=$?`, so `$?` was the if-statement's own status (always 0): a failing "
    "stage was reported as (rc=0) and the script exited 0 — a failed build "
    "looked green.** Capture the status immediately after the command, before "
    "any `if`/`local`/`printf`. The same trap as D-494 (`local rc=$?`) but on "
    "the `if` path (SP340, D-667).\n"
)
marker = '- **`check-doc-gates.sh` now lists every gate as a repo-root-relative '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

