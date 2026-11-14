import io

# ---------- plan.md ----------
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP240：PARTIAL 记录改为硬失败 + `local rc=$?` 状态捕获缺陷——'
        '树覆盖门禁原先对 PARTIAL 仍 rc=0/PASS（PASS 文本与事实不符），改为 PARTIAL 与 GAP 一样 exit 1，'
        '新增显式 `--warn-partial`（仅 gap=0 时生效，GAP 永不可豁免），每条路径都打印 `RESULT:` 判定行；'
        '`build-all.sh` 阶段 13 注释同步。自测补 `RESULT:` 判定断言 + partial-only 夹具（GAP 存在时 partial 分支不执行，'
        '变异会存活）。**变异 5/5 KILLED**（partial 改 PASS / warn 豁免 GAP / PARTIAL 计数被吞 / GAP 计数被吞 / OK 分支不可达），'
        '还原后 sha256 逐字节一致。**连带发现 `local rc=$?` 永远捕获 0**（`local` 内建自身状态为 0），'
        '共 10 处：`build-all.sh` run_stage 1 处、`tls12-interop.sh` 7 处、`tls13-interop.sh` 2 处、'
        '`tls12-resume-interop.sh` 1 处（`${PIPESTATUS[1]}` 同型）——后果是 TLS 互操作门禁的"握手失败"分支实际不可达；'
        '修复后 tls12 **68+14 全过**、tls13 **42 全过**。真树红/绿：截断记录 → `RESULT: FAIL` rc=1，重跑 124/124 → PASS rc=0。'
        'build/SP240-PARTIAL-HARD-FAIL-AND-RC-CAPTURE.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# ---------- process.md ----------
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP240 — PARTIAL 硬失败 + local rc=$? 状态捕获缺陷
**改动**：`check-tree-coverage.sh` 把 PARTIAL 从"报告但 exit 0"改为 exit 1，
新增 `--warn-partial`（只在 gap=0 时生效，GAP 不可豁免），并让每条路径都打印
`RESULT:` 判定行（原 `[ "$gaps" -eq 0 ] || exit 1` 在判定行之前退出）。
`build-all.sh` 头部与阶段 13 注释同步。
**自测补强**：主夹具必须出现 `RESULT: FAIL` 且不得出现 `RESULT: PASS`；
GAP-only 夹具在 `--warn-partial` 下必须仍 FAIL；新增 partial-only（gap=0）夹具，
因为 GAP 存在时 partial 分支不执行、该分支上的变异会存活（实测存活过一次）；
`--warn-partial` 在完整夹具上必须 rc=0。
**变异 5/5 KILLED**：partial 改 PASS / warn 豁免 GAP / PARTIAL 计数被吞 /
GAP 计数被吞 / OK 分支不可达；还原后 sha256 与变异前逐字节一致。
**连带发现 D-494**：`local rc=$?` 捕获的是 `local` 内建自身的状态（0），
因此 `build-all.sh` 的 `run_stage` 把任何失败阶段报成 `(rc=0)`；同型共 10 处
（`tls12-interop.sh` 7、`tls13-interop.sh` 2、`tls12-resume-interop.sh` 1），
使 TLS 互操作门禁的"握手失败"分支实际不可达。修复为 `rc=$?`；
tls12 **68+14 全过**、tls13 **42 全过**（修复前后结论一致，说明此前失败分支从未被触发）。
**真树红/绿**：截断 `wsl-release-native` 记录为 1/124 → 门禁 `RESULT: FAIL` rc=1；
重跑完整套件 124/124 → `RESULT: PASS` rc=0。
报告 `build/SP240-PARTIAL-HARD-FAIL-AND-RC-CAPTURE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

