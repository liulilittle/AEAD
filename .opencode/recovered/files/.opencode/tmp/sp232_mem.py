import io

# plan.md
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP232：清掉 SP227 漏掉的 `/tmp` 残留（`perf-floor-gate.sh`、`verify-s390x-gate.sh`、'
        '三个 `ed25519/*.sh`、`gen-kats.py`，共 6 文件），全部改到 `$ROOT/.opencode/tmp`；'
        '`perf-floor-gate --selftest` 仍 **56/56**，`bash -n` 通过，仓库内已无真实 `/tmp` 引用。'
        '端到端跑 8 个 TLS 门禁：6 个 EXIT=0（tls12/tls13/tls12-psk/tls12-resume/ssl3/test-tls-asio），'
        '**两个 FAIL 且是第 3 阶段死分支**——`tls-legacy-gate.sh` 与 `sp5-tls-gate.sh` 引用的'
        '`gen_legacy_oracle.py`/`gen_tls10_vectors.py`/`gen_oracle_vectors.py` **全仓库不存在**（D-481）。'
        '另修 `ed25519/*.sh` 默认构建目录指向文档目录 `$ROOT/build` 的失配（D-482），'
        '修后负控 EXIT=0 且真的抓到注入缺陷。build/SP232-TMP-AND-TLS-GATES.md，D-481/D-482。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# process.md
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP232 — /tmp 残留清零 + 8 个 TLS 门禁端到端；两个门禁第 3 阶段是死分支
**A. /tmp 残留（SP227 漏网）**：全仓库扫 `mkfifo`/socket/hardlink/`/tmp` 后，发现 6 个文件
仍把临时目录写在 WSL `/tmp`：`perf-floor-gate.sh:92`、`verify-s390x-gate.sh:84`、
`ed25519/{ct_negative_control,interop,redgreen}.sh`、`gen-kats.py:23`。全部改到
`$ROOT/.opencode/tmp`（各补 `mkdir -p`；gen-kats.py 同步改 docstring）。
`bash -n` 5/5 通过；`perf-floor-gate.sh --selftest` **56/56 PASS**（改动无回归）；
`mktemp -d` 落 `.opencode/tmp` 实测 OK；仓库内已无真实 `/tmp` 引用（仅注释与
`/tmp/nowhere` 负测字符串）。
**B. 8 个 TLS 门禁端到端**（`build/sp232-tls-gates.log`）：
`tls12-interop` / `tls13-interop` / `tls12-psk-interop` / `tls12-resume-interop` /
`ssl3-interop` / `test-tls-asio` **EXIT=0**；`tls-legacy-gate` 与 `sp5-tls-gate`
**EXIT=1**，两者第 1、2 阶段全绿（15/15、12/12），第 3 阶段 `vector freshness` FAIL。
**C. D-481（死分支）**：第 3 阶段依赖 `gen_legacy_oracle.py`/`gen_tls10_vectors.py`/
`gen_oracle_vectors.py`，全仓库 `grep -rln` 只在两个门禁自身、`tests/api/CMakeLists.txt:53`
注释和四个 baked 头里出现——**生成器本体从未存在**，1181 个备份里也没有。
**D. D-482**：`ed25519/*.sh` 默认 `BUILD=${1:-$ROOT/build}`，而 `build/` 是**文档目录**；
改默认 `$ROOT/build-deliver`。修后 `ct_negative_control.sh` EXIT=0 且负控真的报
`rounds flagged: 5/5` + FAILED。
报告 `build/SP232-TMP-AND-TLS-GATES.md`，D-481/D-482。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

