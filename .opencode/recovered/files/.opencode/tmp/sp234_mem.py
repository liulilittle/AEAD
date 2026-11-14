import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP234：`scripts/` 下 79 个脚本按 `build/` 证据清点——64 EVIDENCED、**15 NEVER-RUN**；'
        '其中真正的独立验证门禁是 `aead-mutation.sh`/`digest-mutation.sh`/`cross-arch-identity.sh`/'
        '`build-perf-usability.sh`/`test-async-usability.sh`，其余为辅助/生成器。'
        '**D-483**：SP232 的 `/tmp` 扫描漏了**裸 `mktemp`**，补出 8 处违规并全改到 '
        '`$ROOT/.opencode/tmp`（复扫仅剩 `perf-floor-gate.sh:646`，那处 `$dir` 在仓库内，非违规）。'
        '**D-484**：`digest-mutation.sh` 的 MD5 变异锚点指向早已被内联重构成的旋转表 → `anchor not unique (0)`；'
        '改锚 k=63 末轮、旋转变量 `21u→22u` 后 **PASS（5/5 红→绿）**。'
        '**D-485**：`aead-mutation.sh` 的 `gcm-fragment-fold` 红证缺失——'
        '`aead_gcm.c:626` 带尾消息要求 fused 前缀 ≥3584，而 `aead_fragment_consistency` 最长 1024 '
        '⇒ fused 内核从未执行；扩 `g_lens` 到 3584/4096/8192 且 `FRAG_MAX` 1024→8192 后 '
        '**PASS（7/7 红→绿）**、build-deliver 124/124。build/SP234-NEVER-RUN-GATES.md，D-483/D-484/D-485。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP234 — 脚本覆盖清点 + 两个变异门禁首次跑通并修好
**清点**：`scripts/` 79 个脚本按 `build/` 文件名与顶层日志内容匹配：64 EVIDENCED、
**15 NEVER-RUN**、0 SELFTEST-ONLY。15 个里多数是辅助/生成器（`ed25519/*.py`、
`floor-model/*.py`、`gen-*.py/.sh`），真正的独立门禁是 `aead-mutation.sh`、
`digest-mutation.sh`、`cross-arch-identity.sh`、`build-perf-usability.sh`、
`test-async-usability.sh`。
**D-483**：SP232 扫描只匹配 `"${TMPDIR:-/tmp}/..."` 与字面 `/tmp`，漏掉**裸 `mktemp`**；
补出 8 处违规（`aead-mutation.sh`、`digest-mutation.sh`、`gen-vectors.sh`、
`oracle-diff.sh`、`qemu-matrix.sh`、`qemu-smoke.sh`、`ssl3-interop.sh`、
`tls12-resume-interop.sh`），全改到 `$ROOT/.opencode/tmp`；`bash -n` 8/8。
**D-484**：`digest-mutation.sh` 的 MD5 锚点指向已被内联重构成的旋转表（出现 0 次）
⇒ `MUTATION-SETUP-FAILED md5-s3`；改锚 k=63 末轮、旋转变量 `21u→22u`。
**D-485**：`aead-mutation.sh` 的 `gcm-fragment-fold` 绿——与 #1 变异代码完全相同，
但 #1 打 `aead_backend_parity`（RED）、#6 打 `aead_fragment_consistency`（绿）。
根因：`aead_gcm.c:626` 带尾消息要求 fused 前缀 ≥3584 才走 fused 内核，
而该测试最长 1024 ⇒ fused 从未执行。修法：`g_lens` 扩 3584/4096/8192 +
`FRAG_MAX` 1024→8192（不扩则所有模式因缓冲溢出报 `one-shot seal failed`）。
**结果**：`digest-mutation.sh` **PASS 5/5 红→绿**；`aead-mutation.sh` **PASS 7/7 红→绿**；
`build-deliver` **124/124**。
报告 `build/SP234-NEVER-RUN-GATES.md`，D-483/D-484/D-485。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

