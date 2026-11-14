import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP236：`check-tree-coverage.sh` 接进 `build-all.sh` 阶段 13（默认开、`--quick` 也跑、'
        '`--no-tree-coverage` 可跳）——**接线即见效**：首次完整跑时前 12 阶段全绿但工具超时，'
        '门禁立刻报 1 GAP 并 exit 1。另修矩阵四处：**D-488** `aead_openssl_diff` 原生 33.4 s、'
        'qemu 190–202 s 超 120 s 预算 → 加 SLOW 规则（删规则 7 格 TIMEOUT、恢复全 SLOW）；'
        '**D-489** `test_pq_simd` 绕过分发直调 AVX-512VL 内核 → 加 AVX2/VL 门控'
        '（变异删门控 → EXIT=132，还原全 0）；**D-490** 矩阵把源码当测试 → 加 ELF magic 过滤；'
        '**D-491** `test_aead_gcm` 把"无加速后端"当断言失败 → 改条件跳过。'
        '**D-492**（未闭环）`test_constant_time` 矩阵内偶发 FAIL（单元格每次不同，隔离 8/8 全过）'
        '——已加 flock 串行化缓解，彻底消除需定判定口径。build/SP236-TREE-GATE-AND-QEMU-MATRIX.md，'
        'D-488/D-489/D-490/D-491/D-492。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP236 — 树覆盖门禁接入 build-all；修 qemu 矩阵四处缺陷
**接线**：`build-all.sh` 新增阶段 13「tree coverage gate」（默认开、`--quick` 也跑、
`--no-tree-coverage` 可跳），`--help` 同步。首次完整跑：前 12 阶段全绿但工具 1800 s
超时中断在矩阵；门禁立刻报 **1 GAP**（`build-deliver`、`wsl-release-native` 的 LastTest
被覆盖/清空）并 exit 1——证明它能捕获"流水线自己弄丢的执行记录"。
**D-488**：`aead_openssl_diff` 原生 33.4 s、qemu 190–202 s（5.7x）超 120 s 预算，
测试本身 rc=0。加 `SLOW` 规则（只豁免超时）。变异：删规则 → 7 格 TIMEOUT、EXIT=1；
恢复 → 全 SLOW(expected)、EXIT=0。
**D-489**：`test_pq_simd` 的 `pq_simd_keccak_x4_tiers` 无条件直调 AVX-512VL 内核，
而 qemu 的 Haswell/Skylake/max CPUID 报 avx512vl=0（实测探针）⇒ 14 cell SIGILL。
加 `AEAD_CPU_AVX2` 前置 + VL 直调的 `AVX512F|AVX512VL` 条件；派发调用保持无条件。
原生 avx512vl=1/tier=2/9/9（VL 真跑），qemu 全 0。变异：删 AVX2 门控 → qemu64
EXIT=132；删 VL 门控 → Haswell EXIT=132；还原全 0。**放弃给 max 加 SIGILL 豁免**
（D-243 规则：会掩盖真机回归）。
**D-490**：矩阵 `collect_tests()` 把 `test_pq_simd.c` 当测试（FAIL(1)）。
加后缀排除 + ELF magic 双重过滤；`--list` 计数 1→0。
**D-491**：`test_aead_gcm` 的 fused gate 断言"后端非 soft"，在无 AES-NI/VAES 的
qemu 模型上失败——库正确回退 soft。改条件跳过；原生 12/12、0 跳过，qemu 全 0。
**D-492（未闭环）**：完整矩阵两次各 1 格 `test_constant_time` FAIL，**单元格每次不同**
（qemu64/soft、Westmere/soft），同格隔离 8/8、6/6 全过；`--log` 显示 `4 run, 3 passed`
（测试自身 case 失败，非崩溃）。根因高置信为 Welch t 负载敏感（ctest 早有此认知，
见 `tests/modes/CMakeLists.txt:27` 的 RESOURCE_LOCK）。已给矩阵的 constant_time 单元格
加 `flock` 串行化；仍偶发。彻底消除需定判定口径（安静期重试 vs 放宽阈值）。
**最终状态**：矩阵约 940 格，仅剩 3 格非绿——2 格是 DELIVERY.md 已记录的 XTS VAES-512
qemu 限制（D-243，禁止加豁免），1 格是上述偶发。`build/wsl-release-native` 124/124。
报告 `build/SP236-TREE-GATE-AND-QEMU-MATRIX.md`，D-488…D-492。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

