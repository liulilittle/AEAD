import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP239：`scripts/probes/` 与 floor-model 可执行性清点——**5/5 探针编译并运行通过**'
        '（sha3 BMI 504.28 ticks/perm 落在 SP215 记录的 491–538 带内；sm4-ctr-floor 9.58 cyc/block '
        'vs 模型 10.63，delta -9.9%；sm4-round-cost 16.6 周期/轮、sbox+L() 占 59%），'
        '**5/5 floor-model Python + x86_microbench 全部 EXIT=0**，`floor_model` ctest 1/1 Passed。'
        '现场复核 sha3 两个 floor 隐含 perm 成本 595.68/596.16（互差 0.08%，印证"共享同一设计点"）。'
        '踩坑：`sm4-round-cost-probe.c` 头部明确要求 `-mavx512vl`（否则 gcc 报 target specific option '
        'mismatch 且旧二进制静默运行，D-317 家族）。另分类 101 个非测试 ELF：45 个自有临时探针、'
        '56 个 CMake 正常产物。build/SP239-PROBES-AND-FLOOR-MODEL.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP239 — scripts/probes/ 与 floor-model 可执行性清点
**5/5 探针编译并运行通过**：`sha3-permutation-probe`（BMI 504.28 ticks/perm，落在
SP215 记录的 491–538 带内；avx512 784.25）、`sm4-block-entries-probe`、
`sm4-cbc-chain-probe`、`sm4-ctr-floor-probe`（9.58 cyc/block vs 模型 10.63，delta -9.9%）、
`sm4-round-cost-probe`（16.6 周期/轮，sbox+L() 占 59%）。
**5/5 floor-model Python + x86_microbench 全部 EXIT=0**；`scripts/check-floor-model.py`
存在，`floor_model` ctest 在每棵树注册，本轮实跑 1/1 Passed。
**文档一致性现场复核**：sha3 两个 floor 隐含 perm 成本 **595.68 / 596.16**（互差 0.08%），
印证 floor-model 文本"两个下限共享同一设计点"；探针实测 504.28 低于隐含值，与 SP215
记录的"内核比设计点更快、floor 高出约 6.2%/9.56%"一致，不是回归。
**踩坑**：`sm4-round-cost-probe.c` 头部明确要求 `-mavx512vl`（`_mm_rol_epi32` 是
AVX-512VL 内建），否则 gcc 报 target specific option mismatch 且 `.opencode/tmp/` 里的
旧二进制会**静默**被运行（D-317 家族）——本轮第一次尝试即踩，补上后通过。
**分类**：30 棵树共 101 个非测试 ELF 可执行文件 = 45 个自有临时探针（已由各自 SP 覆盖）
+ 56 个 CMake 正常产物（bench/stress/async/tls*_interop/ossl_oracle/verify_kats 等）。
报告 `build/SP239-PROBES-AND-FLOOR-MODEL.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

