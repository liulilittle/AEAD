import io

# plan.md
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP231：端到端跑完 SP227 只做过语法核对的五个门禁——`install-consume.sh` **PASS**'
        '（config/version/头文件 42/42/消费者 2/2）、`install-consume-selftest.sh` **7 as expected, 0 unexpected**、'
        '`thread-safety.sh` **PASS**（4/4、halt_on_error=1、1001 插桩点、无 race）、'
        '`tls1011-interop.sh` **16/16**、`tls1011-extra-interop.sh` 修复后 **13/13**。'
        '**回归 D-480**：SP227 把该脚本工作目录搬到 `$ROOT/.opencode/tmp`（`/mnt/f` 是 Windows 挂载）后 '
        '`mkfifo` 报 "Operation not supported"；三处 FIFO 改**匿名管道**后全部重协商通过。'
        'build/SP231-GATE-E2E-RUN.md，D-480。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# process.md
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP231 — 五个门禁端到端跑完；修好 SP227 引入的 FIFO 回归
`install-consume.sh` **PASS**（EXIT=0）：config/version 在位、公共头 installed=42 source=42、
下游消费者配置+构建+运行 **2/2 PASS**。
`install-consume-selftest.sh` **7 as expected, 0 unexpected**：5 个负控各自把 gate 弄红（rc=1），
恢复后基线 rc=0——证明 gate 真的抓得住那 5 个历史缺陷。
`thread-safety.sh` **PASS**（EXIT=0）：4 run / 4 passed，`halt_on_error=1`，1001 插桩点，无 race。
`tls1011-interop.sh` **matrix: pass=16 fail=0**（8 suite × 2 方向，对 OpenSSL 3.0.13）。
`tls1011-extra-interop.sh` 修复后 **pass=13 fail=0**（含 2A/2B/2C 重协商）。
**D-480 回归**：第一次跑 `tls1011-extra-interop.sh` 在重协商段失败——
`mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported`。根因是 SP227 把它的
`WORK` 从 WSL `/tmp`（ext4，支持 FIFO）改到 `$ROOT/.opencode/tmp`（`/mnt/f`，Windows 挂载，
不支持 `mkfifo`）。修法：三处 FIFO 改**匿名管道**（`{ writer; } | run_pty ...`、
`openssl s_server ... < <( sleep 2.0; printf 'r\\n'; sleep 15 ) &`），等价且不依赖文件系统。
`bash -n` 通过；`grep -c mkfifo` 只剩注释。
报告 `build/SP231-GATE-E2E-RUN.md`，D-480。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

