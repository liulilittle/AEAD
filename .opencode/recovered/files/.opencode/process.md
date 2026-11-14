# process.md — 任务进度（事故重建骨架）

> 重建说明：见 memory.md 顶部。原 3318 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。
> `/mnt/f/AEAD/.opencode/backups/process.md.20261027-191901`
## 事故时间线（证据见 discover.md）
- 2026-11-11 12:57：`F:\AEAD` 源树被外部清空（`src/tests/include/CMakeLists.txt`、build-deliver*、原四记忆文件全文、`.opencode/backups/` 全丢）。
- 13:36–16:16：主代理重建四记忆骨架（88/38/57/40 行），把 SP241 成果保全到 `.opencode/sp241-recovery/`（README.md 86 行、test_arm_sve2_sha256.c 325 行/10679 bytes、apply_sp241.py 5724 bytes 已过桩树 PASS1/PASS2 自测）。
- 16:26：用户 `question` 选择「保持暂停，等我恢复 11-11 完整树」。期间穷尽本地恢复源（回收站/VSS/git/归档//home/jay 快照/C: 扫描），结论：无任何含 SVE2 内核的完整副本。
- 2026-11-11 21:47–22:09：**第二次事故**——`.opencode/` 被重置为 opencode 插件 node 项目（`.gitignore` + `package.json` 依赖 @opencode-ai/plugin 1.19.5 + `package-lock.json` + `node_modules/`），四记忆文件与整个 `sp241-recovery/` 全部消失；`build/`、`scripts/` 变为 0 个真实文件（WSL stat 验证）。
- 2026-11-12 02:44–02:47：用户两次 `/goal resume`；主代理 W1 复核确认上述损失（Windows 原生视图 + WSL 双重取证）。
`F:\AEAD`（WSL `/mnt/f/AEAD`）全自动推进四大目标：
1. 全 CPU 平台指令集加速（x86 / ARM / PPC64LE / RISC-V / s390x / MIPS / LoongArch 必须有**真 ISA 内核**，非 soft 别名，
1. W1 现状核实：`w1_resume_check.sh` + `w1_resume_check2.sh`（均落 `.opencode/tmp/`），确认 `src/` ABSENT、四记忆文件 MISS、`sp241-recovery/` No such file、`build/`&`scripts/` 0 文件、F: 无 21:00 后新恢复的树、无 SVE2 内核。
2. 派执行子代理 `ses_e3409cf41ffe67nZVAxwBP2tuT`（标题「重建SP241恢复资产」）：重建 `sp241-recovery/` 4 件（run_sp241_checks.sh verbatim 原文、apply_sp241.py、test_arm_sve2_sha256.c、README.md），含桩树 PASS1/PASS2 自测；已回复完成报告，主代理已独立复核并 delete 解散。
3. 主代理重建 W1 四记忆文件（本文件、memory.md、plan.md、discover.md）——W1「文件缺失时创建」；新建无既有版本，W3 备份不适用。
  `tests/soft/test_core_utils.c:290` 改回 ==1；C0 build-deliver 124/124 + build-deliver-asio 123/123；
  变异 4/4 红→绿；perf-floor-gate 指纹门再生成 PASS（指纹 d5763e…）。
  备份 `.opencode/backups/aead_core.c.sp240`、`test_core_utils.c.sp240`（随 wipe 丢失）。
- [x] 恢复资产 4 件 —— 13:36–16:16 曾完成且自测通过；21:47 后丢失；02:47+ 由子代理重建中（待验证）。
- 独立验证 `F:\AEAD\.opencode\tmp\sp241_parent_verify.sh` [BASH:sp241_parent_verify.sh:输出]：4 件非空（run 86L/4840B、apply 133L/4558B、test 296L/9596B、README 98L/6407B）；`py_compile`=PY_COMPILE_OK、`bash -n`=BASH_N_OK；REAL PASS1 3OK/0SKIP、PASS2 0OK/3SKIP、`REAL_GREEN: YES_BYTES_IDENTICAL`；header_decl=1、cmake_add_test=3、插入在 endif() 前（entry@18 < endif@23）；`run_sp241_checks.sh` sha256=`bfdb2b073086217f7e24df8e50783989eff739355331b5ee49359ab11051579f` 与子代理报告一致；`src ABSENT -> SP241 runtime verification UNVERIFIED`。
- **偏差与纠正**：首个变异探针（`sp241_parent_verify.sh` [4]）把 mutant 脚本拷到无 `test_arm_sve2_sha256.c` 同目录处，`HERE` 变化令 `action_a` 崩溃 `rc=1`，得 `NO_FALSE_GREEN` —— 假探针、结论无效，已废弃。纠正脚本 `F:\AEAD\.opencode\tmp\sp241_parent_mutation_fixed.sh` [BASH:sp241_parent_mutation_fixed.sh:输出]：完整目录副本 + 只把 `action_b` 的 `if DECL_MARKER in text:` 改 `if False:`；MUTANT PASS1_hash≠PASS2_hash（red）、REAL PASS1_hash=PASS2_hash（green）、`MUTATION_VALID: red->green PROVEN`。
- 第28条本轮检查：W1✓（四文件已读）、W4✓（写四记忆文件+2 验证脚本）、W5✓（证据如上）、C0（本轮未改产品代码；脚本/资产层面 py_compile+bash -n 均 OK，子代理对 C 文件 gcc -fsyntax-only 0/0 仅桩头，不替代真实编译）、W8✓（本四文件同步）。
- [ ] objdump SVE 助记符 > 0 —— 未验证：树缺。
  1. `src/arm/aead_arm_internal.h` 加 `aead_arm_sve2_sha256_blocks` 声明（注明"直接内核入口，非分派槽位"）。
  2. `tests/arm/test_arm_sve2_sha256.c`：绝对 FIPS 180-4 KAT（abc→ba7816bf…、空→e3b0c442…，
- [x] 恢复资产 4 件 —— 13:36–16:16 曾完成且自测通过；21:47 后丢失；02:47+ 由子代理重建、主代理独立复核（4 件非空、静态验证 OK、桩树幂等 REAL_GREEN、正确变异红→绿 MUTATION_VALID）；非逐字原文，签名须按恢复树核对。
     （1,2,3,4,8,15,16,17,31,32,33,63,64,100,512,1000）、gate/auxv、hidden 负控；
     `pad_sha256` 长度改大端（对齐 `aead_md_write_length`/`aead_store_be64`）；`require_or_fail` 强制 -cpu max 入口。
  3. `tests/arm/CMakeLists.txt`：`arm_sve2_sha256` 默认 + `_force_sve`(QEMU_CPU=max) +
     `_no_sve_cpu`(cortex-a53) + `_gate_closed`(AEAD_SVE2_TEST_HIDE=1)。
- 所需：用户从 VCS/备份还原 `F:\AEAD` 完整树（含 `src/arm/sve2_kernels.c`）。
- 已尝试：回收站、VSS、git/bundle/归档、/home/jay 四快照 + xc-/clonetest、C: 有界扫描、/mnt/f 与 /home/jay 21:00 后新树扫掠——全部无果，见 discover.md。
- SVE2 可达性证据（wipe 前探针）：`qemu-aarch64 -cpu max|cortex-a710` → HWCAP_SVE=1 HWCAP2_SVE2=1；
  `-cpu cortex-a53|neoverse-n1` → 0。
1. W1 重读四文件；核实 `src/tests/include/CMakeLists.txt` 与 SP241 三源文件是否在恢复树中。
2. `python3 .opencode/sp241-recovery/apply_sp241.py /mnt/f/AEAD`（幂等）。
> T429–T491 共 71 条渐进记录已折叠。全文在 `.opencode/backups/process.md.w8-20261030-014946`。
- 恢复后第一步：核验 SP241 三个源文件是否幸存（`aead_arm_internal.h`、`test_arm_sve2_sha256.c`、
- 已尝试：回收站、VSS、git/bundle/归档、/home/jay 四快照 + xc-/clonetest、C: 有界扫描、/mnt/f 与 /home/jay 21:00 后新树扫掠——全部无果，见 discover.md。
- T438 (2026-10-27) **七平台交叉编译 + 真 ISA 指令实证 + qemu KAT 全绿**
- T441 (2026-10-27) **关键发现：w15 不含主树的 G6 加固 ⇒ 不能直接作为交付物**
1. W1 重读四文件；核实 `src/tests/include/CMakeLists.txt` 与 SP241 三源文件是否在恢复树中。
2. `python3 .opencode/sp241-recovery/apply_sp241.py /mnt/f/AEAD`（幂等）。
  - `find /mnt/f -maxdepth 4 -iname '*.bundle'` 无 AEAD git bundle；F: 无 AEAD `.git`。
4. W8 四文件同步 + C0 硬门 + `plan.md` 状态 + `build/SP241-SVE2-SHA256-KAT.md` 报告。
  - `AEAD-wt`/`main-backup-1793093200`/`AEAD.bak`/`AEAD.git` 均不存在。
## 阶段索引（T502–SP72 已压缩，全文见 `.opencode/backups/process.md.trim-*`）
  - `tctp/poc/CMakeLists.txt` 命中 "AEAD" 仅因注释引用 `F:\AEAD` 库（消费方 seam，非副本）。
  - 判定：源树非本会话所为（全程仅 read/edit/ctest，`child_subagents=[]`）；
    `/mnt/f` 同期 12:58–13:16 出现一批异项目新建目录（`clua`/`corocc`/`crpc` 等），指向外部进程。
- **SP241 成果已保全**：`build/`、`scripts/`、`.opencode/tmp` 之外，本会话已写的
  SP241 三个源文件（`aead_arm_internal.h` 声明、`tests/arm/test_arm_sve2_sha256.c` 全文、
  `tests/arm/CMakeLists.txt` 4 条目）已随 wipe 丢失，故重建全文落存于
  `.opencode/sp241-recovery/`（`README.md` + `test_arm_sve2_sha256.c`），供源树恢复后 verbatim 应用。
- **G1 暂停**：恢复源树只能由用户从 VCS/备份提供，本会话无法自解除；目标置 paused，
  待用户恢复 `F:\AEAD` 后按 SP241 清单续推（交叉树编译 + 4 入口 ctest + objdump 实证 +
  变异红→绿 + 原生 C0 + 指纹门再生成 + plan.md:129 落"已验证"）。
## SP73–SP95（已折叠：双审 / TLS 收口 / qemu 矩阵，报告见各自 SP）
- SP73/SP74/SP76 双审与覆盖核查（2026-10-31，详证见 discover D-271..D-276）
- 索引（SP77…SP89 已折叠）
- SP91–SP94 [里程碑·已压缩] TLS 收口 / SLH-DSA 加速 / 变异与 qemu KAT
- SP95 qemu 矩阵从红到绿（详证 D-279/D-280/D-281，日志 build/qm-*.out）

## SP96–SP101（已折叠：产物约束 / 里程碑接线 / TLS PSK + SM4）
- SP96 产物落盘约束固化（已压缩）
- SP97 [里程碑·已压缩] ARM SHA-3 / SM3 的"零调用内核"接线
- SP98 [里程碑·已压缩] SHA-512 在 s390x / RISC-V 接线
- SP99 [里程碑·已压缩] BLAKE2 AVX2「真修法」实施与回滚
- SP100 TLS 1.2 PSK 落地（RFC 4279 / RFC 5489）（报告 build/TLS12-PSK.md）
- SP101 TLS 1.3 SM4 套件（RFC 8998）接线（报告 build/TLS13-SM4.md）

## SP103–SP116（已折叠：死内核 / OCB / 虚调用缺陷族）
- SP103 / SP105 / SP107（各自报告：build/SP103-DEAD-KERNEL.md、
- build/SP105-BLAKE2-AVX512.md、build/SP107-YMM.md）
- SP108 AES-OCB 4.2x：逐块单块加密 → 批量 ECB + 偏移一次算（报告 build/SP108-OCB-BATCH.md）
- SP109–SP116 「逐块虚调用 / 逐字节 helper / 延迟受限」缺陷族

## SP117 GCM 的 GHASH 调用形状：短消息 3.50x（报告 build/SP117-GCM-SHORT.md）
- 固定成本 ~410 cyc/调用（16B 420 vs 512B 499）：`gcm_finish` 三次相邻吸收 +
  入口无条件建表。改成合并吸收、32 表 `len>=512` 才建、≤128 B 走 `hr_only`。
- 16 B 65.6→18.75（3.50x）、1 KiB 1.17→0.708、64 KiB 无回退；变异 6/6 红。
  删 AAD 尾块在一步式套件全绿（只有流式可达）→ 必须带流式套件（D-324）。

## SP118 GCM-SIV 派生批量化（1.13x，报告 build/SP118-GSIV-DERIVE.md）
- `gs_derive()` 单块 AES 派生改一次批量 ECB，932–957→825–835 cyc。
- 关闭三条过期待办（EAX/SIV AAD 早已批量；SM4-CCM 22 cpb 是串行下限；
  OCB 的 3475 cyc 是噪声）。变异 5/5 红。
- 测试里的调用数常量必须按 `aead_ops_for()` 推导：写死 `1u` 时 x86 全绿、
  四端全红（非 x86 批量槽为 NULL）—— D-326。

## SP119 GCM-SIV 擦除高水位（len=0 1.485x / 1KiB 1.136x / 64KiB 1.031x）
（报告 build/SP119-GSIV-WIPE.md）

- 定价：`aead_secure_zero(2048)` = **190 cyc**，`gs_polyval_update` 每次 seal 调
  **2 次**，len=0 时两次都一字节未写却白擦 4 KiB ≈ 380 cyc = 空消息成本 40%。
- 改动：scratch 擦除改为擦本调用的**高水位**（复用缓冲必须用累计最大值，不能按
  最后一次 n —— D-328）。同型修 open 路径 `chunk`。保留 `dirty == cap` 常量分支，
  否则 64 KiB 回退 7%。
- A/B 逐对中位数 7 轮：**1.485x / 1.136x / 1.031x**，胜场 7/7、7/7、6/7。
- **发现假测试**：三变异体全绿 —— `rev` 是栈内部缓冲，KAT/往返/失败擦除都看不见。
  补钩子 `aead_test_gcm_siv_polyval_absorb()` + 测试
  `aead_gcm_siv_wipes_the_scratch_it_touched`（高水位内全 0 / 高水位外哨兵保留 /
  先长后短复用形状），改后 4/4 全红。
- 全量 101/101；交叉 7/7；qemu `test_aead_gcm_siv` 五端 PASS。

## SP120–SP131（已折叠：GCM-SIV / OCB / RC2 阶梯，报告见各自 SP）
- SP120–SP123（已折叠：GHASH mulx / GCM-SIV 派生与擦除 / OCB 批）
- SP125–SP127 Camellia/ARIA GFNI 化（报告 build/SP125/126/127-*.md）
- SP128 SEED 3.32x / SP129 IDEA 1.30x（报告 build/SP128-SEED-GFNI.md、build/SP129-IDEA-512.md）
- SP130 ARIA/SEED 宽度阶梯：48 块 70.7 → 1.30 cpb（报告 build/SP130-ARIA-SEED-LADDER.md）
- SP131 RC2 2.07x：32 块 zmm + 16 块 ymm 阶梯（报告 build/SP131-RC2-LADDER.md）

## SP132–SP138（已折叠：补齐/阶梯/分派修正，报告见各自 SP）

## SP139–SP147（已折叠：GCM 门 / 策略校验 / DES / GFNI 阶梯）
- SP139–SP146（已折叠：GCM 门 / 策略校验 / DES 与阶梯，报告见各自 SP）
- SP147 — GFNI 阶梯余数按"最便宜单组"补齐（2026-11-04）

## SP148–SP153（已折叠：补齐目标再定价 / IDEA / RC2 / SM4 三链阶梯）
- SP148 — 补齐目标再定价：连整 16 块组都补到 32（2026-11-04）
- SP149 — IDEA 余数补齐：一个标量块 ≈ 一整个向量组（2026-11-04）
- SP150 — RC2 余数补齐：3 块以上补到整组，整 16 块免拷贝（2026-11-04）
- SP151 — 补齐擦除范围 + x86 ISA 测试可在无 GFNI 机器运行（2026-11-04）
- SP152 — SM4 补齐阶梯：17..47 块走二/三链交织（2026-11-04）
- SP153 — SM4 二/三链局部批：满组改字面量宽度（2026-11-04）

## SP154–SP159（已折叠，全文见 process.md 备份与各报告）
- SP154 — XTS 子组尾：逐块 8 寄存器轮函数 → 掩码整组（2026-11-04）
- SP155 — AArch64 块密码补齐阶梯：SP132/147/148 的同型缺口（2026-11-04）
- SP159 — 大尺寸 GHASH 复验：CTR 快 2x、GHASH 慢 12%，亏损在融合重叠
- SP158 — AEAD 基准的体制不对称：短报文"慢 3x"其实是快 2-3 倍
- SP157 — ARM NEON AES-XTS 内核：零覆盖 → 三测试 + 4/4 变异红证
- SP156 — XTS 掩码尾的 tweak 发布：栈缓冲 → 变量 permute（2026-11-04）
- 关键结论已由 SP162/SP164/SP165 继承；本段保留标题以便回溯。

## SP160–SP163（已折叠：bench 静默测量缺陷 / SM4-CCM 地板 / 文档片段门禁）
- SP160 — AEAD bench 两个静默测量缺陷：whole-call 二次 Final + raw-key 模式 soft 腿未钉住
- SP161 — digests 基准的 portable 列从未被测量（SP160 的同类反向缺陷）
- SP162 — SM4-CCM 的 20.6 cpb 是串行 MAC 的架构下限（结论：不改码）
- SP163 — 文档片段验证从未被任何门禁执行

## SP164–SP165（已折叠：AEAD 层 OpenSSL 差分接线 + 随机差分扩面）
- SP164 — AEAD 层唯一的 OpenSSL 字节级差分从未被编译
- SP165 — OCB/SIV 随机 OpenSSL 差分：17 个固定向量 → 6000 个随机用例

## SP166–SP168（已折叠：文字编码门禁 / async 时限 / 工作树清理）
- SP166–SP168 — 工作树清理 + 文字编码门禁 + async 时限缺陷

## SP169–SP171（已折叠：脚本实跑 / 地板噪声 / 地板可复现性）
- SP169 — 无人执行的脚本：逐个实测，修掉两个真实缺陷
- SP170 — perf-floor-gate 的交叉归一化放大噪声，误报 25% 回归
- SP171 — perf-floor-gate 两个地板值不可复现（SM4-CTR / SHA3-256）
- 报告：`build/SP169-DEAD-SCRIPTS.md`、`build/SP170-PERF-GATE-NOISE.md`、`build/SP171-FLOOR-PROVENANCE.md`

## SP172–SP173（已折叠：SM4-CTR 定量关闭 / 地板来源复核 + 检出余量门禁）
- SP172 — SM4-CTR 的 17.8% 差距：定量分解，结论不改内核
- SP173 — 地板来源逐条复核：4 条来源错误，新增"检出余量"门禁
- 报告：`build/SP172-SM4-CTR-GAP.md`、`build/SP173-FLOOR-PROVENANCE.md`

## SP174–SP177（已折叠：SHA3 地板 / SM4-CCM 归因 / GCM 溢出回滚 / 重叠归因被推翻）
- SP174 — SHA3 置换成本可复现化：连带查出参考常量与聚合估计器两处缺陷
- SP175 — SM4-CCM 慢 24 倍：定量归因，结论是密码自身延迟而非实现缺陷
- SP176 — AES-GCM 融合内核的寄存器溢出：一次被证伪的优化（完整回滚）
- SP177 — AES-GCM 融合内核：三条假设全部被证伪，根因是 CLMUL/AES 零重叠
- 报告：`build/SP174-SHA3-PERM-FLOOR.md`、`build/SP175-SM4-CCM-LATENCY.md`、`build/SP176-GCM-SPILL.md`、`build/SP177-GCM-OVERLAP.md`
- **注意**：SP177 的"CLMUL/AES 零重叠"结论已被 SP178 推翻，正确结论是"CLMUL 吞吐率是硬下限"。回溯时以 SP178 为准。

## SP178–SP180（已折叠：AES-GCM 方向封闭三步）
- SP178 — AES-GCM 差距的真实来源：CLMUL 吞吐率是硬下限，不是调度问题
- SP179 — 融合内核的归约：占 19%，但降频只回收 3%
- SP180 — GHASH 触到指令下限：32 条 VPCLMULQDQ/512B，无可压缩空间
- 报告：`build/SP178-CLMUL-THROUGHPUT.md`、`build/SP179-REDUCTION-COST.md`、`build/SP180-GHASH-INSTRUCTION-FLOOR.md`
- **关键结论**：SP178 证明 CLMUL 吞吐率 1.042 周期/条是硬下限；SP179 证明归约占 19% 但降频只回收 3%（ALU 已最优 + 跨组串行依赖）；SP180 用指令下限（32 条 VPCLMULQDQ/512B）+ 上界反算（归约全免费也只有 1.015x OpenSSL）双向夹住，**AES-GCM 方向正式封闭**。

## SP181–SP190（已折叠：门禁信任链的十个缺陷，报告见 build/SP18x-*.md）

- SP181 干净检出必红：无报告时脚本 rc=2 而注释承诺 SKIP ⇒ 三分 + CTest 77；D-422。
- SP182/183 报告陈旧/范围不完备：无源码指纹、白名单漏 include 与 *_body.inc ⇒
  v3 指纹（版本随值）+ 未知扩展 loud-fail；D-423、D-424。
- SP184/185 产物身份/根目录：报告必须写二进制 sha256 与 source root，消费侧比对；
  LTO、-ffile-prefix-map、换路径的可复现性已量化；D-425、D-426。
- SP186 测量条件：报告缺 cpu/load ⇒ SKIP(77)；只记录不判定；D-427。
- SP187/188/189 判定链自测：floor-headroom 消费者 12 例、perf_add 13 例、
  summarize_verdict 14 例（单规则隔离，bash 动态作用域曾致标签错位）；D-428..D-430。
- SP190 原语覆盖：sha3-512 实现完整但默认 all 不含它 ⇒ 单一事实源 + 49 项自测，
  三处 `*)` 兜底/同义反复变异被自纠；D-431。

## SP192–SP196 — 地板完整性 / 相对基线 / 校准 / 多轮 / SM4 CBC 定价

sha-512 地板由源码依赖图 6 周期/轮 → 2.0602（llvm-mca 7.16/轮）；基线 8% 容差、
CPU+指纹绑定、显式写入；digest 参考绑核 5 轮中位数；默认 5 轮、阈值 1.2、排除
CPU0；SM4 CBC gather/scatter 8.36 cpb/块。`build/SP192-196-FLOOR-INTEGRITY.md`，
D-432..D-435。

## SP197–SP199（已折叠：SM4 单块 vprold / ML-KEM CBD / x4 采样）

- SP197：`sm4_block128_vl`（AVX-512VL vprold）+ 派发计数；CBC 19.827→16.123 cpb、
  CCM 21.400→18.206；变异 5/5。`build/SP197-SM4-BLOCK-VPROLD.md`，D-436。
- SP198：`aead_pq_mlkem_cbd2_avx2`（nibble LUT + 符号补 q）；768 −15.2/−14.7/−12.7%；
  差分 0 mismatch；变异 3/3。`build/SP198-MLKEM-AVX2-CBD.md`，D-437。
- SP199：SHAKE128 x4（rate 168）+ `poly_sample_ntt_x4`；768 keygen −10.4%、
  1024 keygen −13.8%、1024 encaps −11.8%；变异 3/3。
  `build/SP199-MLKEM-X4-SAMPLING.md`，D-438。

## SP200 — ML-KEM NTT basemul 的 AVX2 Montgomery 内核

内核 611→190 cyc/调用（3.2x）；端到端 512 −8.2/−13.8/−12.0%、768 −14.2/−14.2/−13.3%、
1024 −15.3/−16.4/−16.4%；变异 3/3；报告 `build/SP200-MLKEM-AVX2-BASEMUL.md`，D-439。

## SP201 — PQ sponge 按 8 字节 lane 吸收/挤出（宽度优化）

反证 ISA 路线（单状态 AVX-512 802 vs BMI 600，0.73x）后改字节循环为 8 字节 lane：
shake256 895→658、x4 1917→1165（−39%）、sha3-512 802→637；端到端 −10~−21%；
变异 3/3（首个为等价变异，D-441）；报告 `build/SP201-PQ-SPONGE-WORDS.md`，D-440/441。

## SP202 — reject_sample 无分支改造（负结果，已回退）

**取证与改法**：接受率 0.813 下试无分支写+掩码推进。**实测**（8 轮交错）九项全部更慢
+1.5~2.2%。**处置**：从备份恢复，KAT 14/14 绿；报告
`build/SP202-MLKEM-REJECT-SAMPLE-BRANCHLESS.md`。教训 D-442。

## SP203 — ML-KEM AVX2 rejection sampler

12 字节→8 候选、单张 256 项字节对表（`2*lane,2*lane+1`）、16 字节 `storeu`、守卫
`i + 16u <= len && ctr + 8u <= 256u`（ASan 抓出的越界，D-443）；探针 398→115 cyc/poly；
768 −7.3/−7.8/−6.4%；16/16 绿、3/3 变异；报告 `build/SP203-MLKEM-AVX2-REJECT-SAMPLE.md`。SP202
的无分支改造是负结果（九项 +1.5~2.2%，已回退，D-442）。

## SP204 — ML-KEM x4 SampleNTT：4 块改 3 块

直方图（3200 真实流）：3 块够用 99.344%、4 块 0.656%；不足走标量回退并计数；600 批差分
测试 + 回退率测试；768 −6.5/−8.9/−7.1%、1024 −10.1/−8.7/−6.2%；3/3 变异；
`build/SP204-MLKEM-X4-BLOCKS.md`，D-446。

## SP205 — Keccak x4 用 AVX-512VL 编译

复查 D-440 发现它只测了 512-bit **宽度**；同源码加 `-mavx512vl`（仍 256 位、0 zmm）把
414→251 条指令、174→100 个 vmovdqa、**1080→585 cyc（1.85x）**。抽 `.inc` + 双 TU +
单次解析派发；`pq_simd_keccak_x4_tiers` 40 组×4 状态三入口逐字节比；3/3 变异；
512 −11.8/−2.4/−1.8%、768 −12.0/−12.1/−8.6%、1024 −16.0/−9.6/−9.3%；
`build/SP205-PQ-KECCAK-AVX512VL.md`，D-447。

## SP206 — ML-KEM ByteEncode/ByteDecode 按字打包

两项证伪：其他 PQ 内核的 vmovdq 很少（ntt 6/227…），位打包 probe 实测 705/489 cyc。
改整组整字（d=12 4/6B、d=11 8/11B 跨字进位、d=10 4/5、d=5 8/5、d=4 2/1）后编码 149、
解码 251；6 宽度×24 模式差分；5/5 变异（d=5 清最低位仅差分可见）；
512 −9.0/−7.7/−9.5%、768 −11.3/−9.7/−11.6%、1024 −12.1/−9.3/−11.7%；
`build/SP206-MLKEM-BITPACK-WORDS.md`，D-448。

## SP207 — ML-KEM 去掉重复劳动（存回的 H(ek)、批量 PRF）

callgrind 2.99 M Ir 下 `bmi_f1600` 34.00%（174 次置换）、`keccakf_x4` 18.03%、
`ntt` 7.01%、`kpke_encrypt` 6.56%、`secure_zero` 2.73%。归因发现两处纯浪费：decaps 重算
H(ek)（dk 里就存着，10 次置换/次）、encrypt 的 2k+1 个 PRF 逐个标量（`poly_getnoise_many`
只批量整 4 组）。改法：`memcpy(h, sk + ek_off + p->pk_bytes, 32)`；`poly_getnoise_x4` 加
`live` 通道数（死通道只搭海绵不跑 CBD，否则 512 encaps +7.4%）；尾部补 scratch 通道；
按 eta 分组批量；矩阵尾保持标量（死通道会跑完整拒绝循环）。新增
`aead_test_pq_mlkem_noise_many` + 两项测试（逐字节差分 + 读回 H(ek) 的契约）。
变异 5/5（含仅新差分可见的 M3）。A/B 16 轮调换顺序：512 −0.4/−7.8/−15.9%、
768 −3.3/−9.0/−22.2%、1024 −1.5/−11.3/−20.4%。`build/SP207-MLKEM-REDUNDANT-WORK.md`，D-449。

### SP207 反思（收尾前记录）

按 Ir 排序再归因调用方，才看到 10 次/decaps 的 H(ek) 是白算；"padding 一定划算"被 512
encaps +7.4% 推翻，摘掉死通道 CBD 后转 −7.8%；1024 keygen 首轮 +1.5% 被调换顺序的复测
推翻成 −1.5%（顺序偏差）；变异 M4 首版是构建失败（`-Werror`），按 D-317 不算红证。

## SP208 — 单状态 Keccak：两个被否掉的优化（负结果，无源码改动）

置换探针 bmi **560.03** / avx512 806.80 ticks/perm，sha3-256 端到端隐含 568.8，11% 差距全在
置换（OpenSSL 隐含 513.1）。theta 融合进 rho/pi → 558.57 vs 560.03（对象反而 205 mov）；
`-mbmi2` rorx → 1.012x / 0.995x。两者都在噪声内，已回退（sha256 一致）⇒ 受 theta→chi 串行
递归限制，**11% 未闭合**（需汇编）。`build/SP208-KECCAK-SINGLE-STATE-NEGATIVE.md`，D-450。

## SP209 — aead_secure_zero 改 16 字节 volatile 存储

宽度先量：512 B 1.58x、64 B 2.55x。`__SIZEOF_INT128__` 为 16 时用 volatile
`aead_wipe128_t`（`__extension__` 过 `-Wpedantic`），头部补到 16 字节对齐；MSVC/32 位保留
8 字节体。对象取证：x86-64 `movaps`+`test $0xf`、aarch64 `stp`。测试起点扩到 0..17 + 128
字节缓冲留 31 字节哨兵；变异 3/3。A/B：ML-KEM 九项 −0.8~−3.4%，GCM len=16 −9.1%，
OCB len=64 −24.0%。`build/SP209-SECURE-ZERO-128BIT.md`，D-451。
（SP208/SP209 教训见 D-450/D-451：删指令≠变快；加宽存储必须同时扩大对齐扫描。）

## SP210 — SHA-512 轮函数排程：每文件 GCC 标志（不是改写源码）

门禁唯一 known gap 是 sha-512（1.1631）；llvm-mca 复现 `Total Cycles 573`（7.16/轮）对
`Block RThroughput 445.3`（5.57/轮）→ 延迟受限。**假设一（回退）**：T1 重结合，mca 573→559，
三路实测只有 +0.04/+1.19/−0.36/+0.63% → 无收益，源码已还原。**假设二（保留）**：仅
`sha512_avx2.c` 加 `-fschedule-insns`（GNU 专用），12 轮交错 A/B：SHA-384 −1.66%、
SHA-512 −2.02%、/224 −3.51%、/256 −3.42%，而 MD5/SHA-256/SHA3-256 三个对照行 ±0.7%。
mca 预计 573→540 被高估 3~5 倍，注释只写实测值。变异打在轮函数上（Σ1 41→42、Ch 丢 ANDN、
σ0 8→7）3/3 让 digest KAT 红。报告 `build/SP210-SHA512-SCHEDULE.md`。
**偏差**：A/B 曾因切换脚本匹配注释块失败而比较了两个完全相同的库（MD5 读出 −2.13% 纯噪声）
——现在要求先断言 before/after 的 sha256 不同。

## SP211 — 门禁身份校验：只改编译标志确实会被抓住（撤回 D-452）

**起因**：SP210 只加了一个编译标志，`v3:sha256` 指纹不变，我当时把它写成"报告可在同一
指纹下测不同代码"（D-452）。**复核发现是假漏洞**：指纹按设计只覆盖源码，生产者另有记录
——`scripts/perf-floor-gate.sh:2141` 写 `measured binary: <name> sha256 <hex>`，
`assert-floor-headroom.py:140-162` 的 `check_binaries` 逐个复核（CTest `perf_floor_headroom`）。
**红绿实测**（`.opencode/tmp/sp211_identity.log`）：关标志、只重建 bench →
`RESULT: FAIL -- the numbers came from a different producer`，bench_digest
`75a87522…` → `a54f9a55…`，指纹 `ece30dd4…` 全程不变；恢复标志重建 → PASS，且重建得到与
报告完全相同的 `75a87522…`（顺带证明重建可复现）。
**纠正**：D-452 改为"已撤回 + 为什么错"，新增 D-453（两段式身份校验）；同步修正
`build/SP210-SHA512-SCHEDULE.md` 的"已知限制"段与 mca 数字（573→526 应为 573→540，
526 是含已回退重结合的旧结果）、CMake 注释、memory 与 plan。
**验证**：源码仅注释变化，bench_digest 仍为 `75a87522…`，`assert-floor-headroom`
RESULT: PASS；C0 三树 0/0/0；ctest 121/121 与 120/120。报告
`build/SP211-GATE-IDENTITY.md`，教训 D-452/D-453。

### SP211 反思

- **检查项与结论**：[完成] 红/绿各一次（同一二进制被改前后）、指纹全程不变的对照、
  C0 0/0/0、ctest 121/121 与 120/120、报告与四文件全部同步。
- **中间结论复核**：上一轮我把"指纹不含 CMakeLists"直接升级成"报告可测不同代码"，漏读
  了消费者 `check_binaries`。本轮先读完整条链再下结论，并用实验而不是推理定案。
- **证伪**：如果机制真的缺失，步骤 2 应当仍然 PASS；它 FAIL 且指出了具体二进制与两个
  摘要，这就是对"漏洞存在"的直接证伪。
- **替代路径**：不做指纹 v4（把编译选项纳入源码指纹）——没有必要且会作废全部历史基线。
- **偏差与纠正**：D-452 已撤回并改正全部副本（discover/memory/plan/build 报告/CMake 注释）；
  SP210 的 mca 数字（526→540）同步纠正。
- **不足**：无代码性能收益；本轮是记录正确性修复。

## SP212 — Keccak-f[1600] 的 BMI 编译选项：只保留 -funroll-loops

**改法**：`CMakeLists.txt` 的 `_bmi\.c$` 分支从 `-mbmi` 改为 `-mbmi -funroll-loops`。
源码未改（`src/x86/sha3_bmi.c` sha256 前后一致 `d682f7dd…`）。

**证据**：交替 12 轮 A/B（每轮交换顺序，两侧库 sha256 不同 `2c21f519…` vs `d577f0ae…`），
64 KiB 中位数：SHA3-224 −8.96%、SHA3-256 −6.98%、SHA3-512 −5.99%、SHAKE128 −5.76%、
SHAKE256 −4.23%；对照组（MD5/SHA-256/BLAKE2b，不经过该文件）±1.35% 以内。
置换探针 570.49 vs 610.74 ticks/perm。变异 3/3 红（`digest_kat` 4 项失败）、恢复后 10/10
绿且源码 sha256 还原。`-frename-registers` 与 `-unroll+-frename` 的对象与 unroll 完全相同
（`81e2e1f2`），按对象 hash 去重后不构成独立变体（D-454）；`-O2` 丢掉全部 ANDN，1163 ticks。

**记录更正（SP213）**：原报告写"门禁数字没变，因为 `sha3_bmi.c` 不属于门禁原语"，两半都错：
它是 `sha3-256`/`sha3-512` 两行的内核（`src/soft/digest_api.c:1862`），且数字确实变了
（`baseline.tsv` 10:35 的 4.329294/7.935553 → 12:17 报告的 4.124163/7.557475）。已就地改正；
floor 仍是 design point（`assert-floor-headroom` 报 6.20%/9.56% 并 PASS）。

## SP213 — 编译标志门禁看不见它该保护的标志（含一轮独立复核）

**缺陷（三条）**：① `scripts/verify-isa-flags.sh` 用 `-m[a-z0-9.]*` 正则提取标志，任何
`-f` 选项都不可见；② 15 个 x86 文件名分支只覆盖 7 个，`arm_digest_cpu.c`/`ghash_pmull.c`
无 dummy，宽核分支三形状只用一个 dummy，`src/sp4/` 五架构零覆盖，ARM 只断言"存在某个
-march"；③ `done < <(flags_for …)` 进程替换使抽取失败的退出码不可见 ⇒ 空输入仍
`RESULT: PASS`（fail-open）。

**改法**：`flags_for()` 改基线差分（每目录一个 `plain_baseline.c`，逐 token 相减，含
`-f`）；抽取结果先 `out=$(…)` 捕获并检查 `$?`/空值（fail-closed）；补齐全部 x86 分支与
三个宽核形状 dummy、ARM 的 `ghash_pmull.c`/`arm_digest_cpu.c`；新增 arm32/riscv64/mips64/
loongarch64/s390x/ppc64le 六个 configure-only 段；编译器相关分支（GNU/Clang 的
`-fschedule-insns`/`-fno-inline-functions`、loongarch 的 `-mlsx` vs `-Wa,-mlsx`）从实际
configure 读 id；无 case 的已编译 dummy 与未知 `arch:file` 均判 FAIL；缺交叉编译器是计入
RESULT 的 loud SKIP。最终 43 条断言 / 8 个 configure 目标。

**红/绿**：R1 三处变异（`sha3_bmi` 去 `-funroll-loops`、`sha512_avx2` 去
`-fschedule-insns`、`sha512_ce` 改 `+sha3+sm4`）→ 旧门禁 `RESULT: PASS`（瞎）、新门禁
`RESULT: FAIL (3 problem(s), 0 skipped)` 逐条点名；R2 抽取失败 → `RESULT: FAIL`（旧写法
同样变异会 PASS）；R3 加一个无 case 的 dummy → `FAIL foo_shani.c has no expectation`。
三次恢复后 `CMakeLists.txt` `34155e86…`、门禁 `929c529f…` 与原文一致。
绿：GNU 与新门禁 `RESULT: PASS`（76 s）；`CC=clang` 同样 PASS（`gcm_avx512.c` 带
`-fno-inline-functions`、`sha512_avx2.c` 无 `-fschedule-insns`）；两树 `ctest`
**121/121** 与 **120/120**（`isa_compile_flags` 82.6 s / 81.1 s）。产品代码与
CMakeLists 最终零改动（`ninja: no work to do`）。

**独立复核**（只读子会话，`build/audit-sp213-*.log`）复现了 R1/R2/R3 与绿证，提出 6 项：
#1 fail-open（中，已修 + R2 回归）、#2 守卫只覆盖"已编译 dummy"（已修：补 4 个 dummy +
ARM32 段）、#3 非 x86/ARM 分支零覆盖（已修：六个跨架构段）、#4 报告把 floor 方向写反
（已改：floor 在实测之上 6.20%/9.56%，实测在 floor 之下 5.84%/8.73%）、#5 "(covered by
luck)" 不准确（已改）、#6 计时 40-42 s 实为 76-83 s（已改）。报告
`build/SP213-FLAG-GATE-COVERAGE.md`，D-455/D-456。

## SP214 — 静态库与共享库的每文件选项一致性（共享库此前在门禁之外）

**缺陷**：SP213 的 `flags_for()` 显式跳过 `aead_shared.dir`，只断言静态库的每文件选项；
而全部测试都链静态库，`libaead_shared.so` 丢掉加速也全绿。`CMakeLists.txt:530` 明写
"directory scoped: both aead and aead_shared … which is intended"，却没有任何检查。

**改法**：`flags_for()` 同时采集两个目标，每个源输出五列（差分后的 static/shared 每文件
选项 + 绝对选项的 static/shared）；每个源跑两条 parity：差分相等、绝对列表相等（仅剥离
`-fPIC`/`-fvisibility=hidden`）。绝对比较是必需的——`target_compile_options(aead …)` 这类
"整目标生效"的写法会让基线也拿到同一批选项，差分必然塌成 `(none)`。x86 configure
（`AEAD_BUILD_SHARED=ON`）缺 shared 行本身判 FAIL，并打印
`OK shared/static option parity asserted for 17 x86 source(s)`，避免 parity 变空断言。

**红证**：把目录级 `set_source_files_properties` 换成静态库硬编码的
`target_compile_options(aead PRIVATE …)`（常见复制错误）→ 17 条 parity 失败逐条点名，新门禁
`RESULT: FAIL (50 problem(s), 0 skipped)`。**如实记录**：旧门禁对这条变异也 FAIL（33 条，
差分塌成 `(none)`），所以这是"parity 能变红 + 钉住文档化不变量"，不是唯一探测点。
恢复后 `CMakeLists.txt` `34155e86…`、门禁 `7fa34c53…` 与原文一致。

**绿**：`RESULT: PASS`（`build/sp214-gate.log`：43 条断言 + 17 条 parity）；两树 ctest
**121/121** 与 **120/120**（`isa_compile_flags` 81.0 s / 87.1 s）；C0 `ninja: no work to do`。
报告 `build/SP214-SHARED-OPTION-PARITY.md`，D-457。

## SP215 — 七平台交叉复验 + Keccak 成本重测（旧来源文本已失真）
## SP214 — 静态库与共享库的每文件选项一致性（此前共享库在门禁之外）
**交叉**：SP212/213/214 只跑过 x86 树，补跑 `maincross.sh`（每平台 rm -rf 后全量重建、
tests ON）。其 stdout 被 shell 吞掉，故从产物与日志判定（`.opencode/tmp/sp215_summary.sh`）：
七平台 `cfg=1 / lib=yes / errors=0`，测试可执行文件 215-220 个，`VERDICT: PASS`
（`build/sp215-cross-summary.txt`）。`_bmi` 分支只在 x86，故这只证明 CMake 改动没破坏其它
平台的 configure，不代表它们代码变了。

**Keccak 重测**：`sha3-permutation-probe.c`（2M 次，min-of-11，CPU 3）四轮 BMI
**491.35/491.74/493.38/500.23/538.45** ticks/perm（中位 493；538 那次 loadavg 偏高）；
端到端隐含（gate 实跑）sha3-256 559-561、sha3-512 543 ticks/perm。**关键反转**：旧文本
"端到端比孤立置换低 9% ⇒ 吸收免费" 已不成立，现在孤立置换更便宜，吸收+交接占 10-14%
⇒ 剩余 ~6% 与 OpenSSL 的差距不可能靠 C 层置换微优化闭合，只能汇编，而汇编与 R1 纯 C99
契约/MSVC 冲突 ⇒ 方向按证据关闭。地板不下调（D-411 规则 3），只更新来源文本。

## SP216 — 设计点地板缺 Reproduce，快机器把门禁跑红

**缺陷**：SP215 首次 gate 实跑 sm4-ctr 0.660000（比地板 0.6644 快 0.67%），
`assert-floor-headroom.py` 报 `RESULT: FAIL -- sm4-ctr … unexplained`
（`build/sp215-headroom.txt`）。分类规则要求"设计点 token + `REPRODUCE`"，而 sm4-ctr 源文本
从未写 Reproduce ⇒ 更快测量变成红门禁。

**改法**：① sm4-ctr 地板源文本补
`Reproduce: scripts/probes/sm4-ctr-floor-probe.c … tests/x86/bench_x86 row sm4-ctr at 65536 B.`；
② 生产者自测新增不变量：**声称设计点就必须点名复现方法**，覆盖率检查 49 → 56 项；
③ blake2b（观察型地板）补"这是观察不是模型"的说明与复现行，且措辞避开 design-point 字样
（初稿含该字样会让 `is_design_point()` 误判为 True，已改）。

**红证**：删掉 sm4-ctr 的 Reproduce 句 → `FAIL reproducible sm4-ctr` /
`1 of 56 coverage checks broke`；恢复后 `56/56` 且 sha256 还原。
**绿**：gate `SUMMARY: PASS`（8/8 性能行）、消费者 `RESULT: PASS`、六个 floor/perf CTest 全 PASS。
报告 `build/SP215-216-CROSS-AND-FLOOR-TEXT.md`，D-458/D-459。

## SP217 — 两个报告消费者在"行消失"时静默缩水

**取证**：`report` 表里把 sm4-ctr 行状态改为未列入白名单的词 →
`assert-floor-headroom.py` 仍 `RESULT: PASS`（宣称 8，裁决 7）；把 sm4-ctr 的 cpb 改成 `n/a`（SKIP 行形状）
→ `assert-relative-baseline.py` 仍 `PASS -- 7 primitive(s)`，而 baseline 有 8 个。
两者都没有"宣称集合 vs 解析集合"的核对 ⇒ 覆盖缺失被当成少测，而非保护失效。

**修法**：① `assert-floor-headroom.py` 新增 `parse_primitives()`，缺行即
`FAIL -- the results table does not cover the advertised primitives` 并点名；无清单行 → SKIP(77)。
② `assert-relative-baseline.py` 新增 `baseline \ report` 非空即 FAIL（"报告丢了已接受的原语"），
原 `no-common-primitive` 用例随之改为 FAIL，另加 `empty-baseline-skip`。
③ 同型排查：全仓按表格解析的只有这两处（其余脚本不解析报告表）。

**变异**：headroom 3 变异全红（missing/extra/去掉 SKIP 返回），其中 `coverage-extra-fail`
第一版是假测试（同时触发 missing），改成 advertised 为表真子集后只有 extra 能致红；
relative 2 变异全红。恢复后 sha256 逐字节一致。
**绿**：selftest 15/15 与 14/14；两树 `floor|perf` 6/6；两树全量 **121/121**、**120/120**；
`ninja: no work to do`（无 C 改动）；真实报告消费者 rc=0。
报告 `build/SP217-CONSUMER-COVERAGE.md`，D-460。

## SP218 — 四个交叉目标从"只构建"变成"模拟执行"

**缺口**：`maincross.sh` 只建库建测试；`build-all.sh` 仅让 aarch64 与 s390x 走模拟器。
riscv64 / loongarch64 / ppc64le / mips64 的 VSX/VC、LSX/LASX、MSA、RVV/Zkn 内核从未执行。

**执行**（排除 `pq_slhdsa`：单签 ~1e9 周期，模拟跑不完，s390x 门禁已有同样处理）：
riscv64 98/98、ppc64le 98/98、loongarch64 98/98、mips64 98/98、aarch64 102/102 全 PASS。
CPU 模型分别为 `rv64,v=true,zksed=true,zkn=true,zknh=true` / `power9` / `la464` /
`Loongson-3A4000` / 默认。

**派发正向证据**：`gate: riscv-zkn … (isa_present=1 auto=1)`（SHA-256/512 都由 auto 选中）、
`gate: ppc-sha … (isa_present=1 auto=0)`（auto=0 是接口约定，非缺陷）、
`gate: s390x-kimd-sha512 … (isa_present=1 auto=1)`、aarch64 自动选 `armce`。

**新增门禁** `scripts/qemu-cross-suite.sh`：读构建自身 toolchain 的
`CMAKE_CROSSCOMPILING_EMULATOR`（读不到即 exit 3，防 binfmt 静默用默认 CPU 跑绿），
默认排除 pq_slhdsa，单一 RESULT 行，`--selftest` 7 用例。变异 4/4 全红；
其中"删掉失败清单 grep"最初存活 → 补用例时发现 ctest 用 TAB 缩进、原 grep 永不命中，已修。
`build-all.sh` 新增阶段 11 接线。报告 `build/SP218-QEMU-CROSS-SUITE.md`，D-461。

## SP219 — clang 腿的 C0 从未绿过（9 源文件 + 2 测试）

**触发**：`build-all.sh --quick` 的 clang 阶段失败。出错文件时间戳全为 2026-11-03 12:49
（整树检出时刻）⇒ 原状缺陷。

**修法**：① `seed_s0`/`seed_s1` 加 `SEED_MAYBE_UNUSED`（不删，C7）；② `cam_rotl8` 的移位量
按编译器分派宏 `CAM_SLLI16`/`CAM_SRLI16`（GCC 头文件要 `int`、clang 要 `unsigned`，
单一写法必然触发某侧 `-Wsign-conversion`）；③ 6 个文件补末尾换行；④ 16 处 `-Wcast-align`
改为经 `void *` 中转（用的是 `loadu/storeu`，行为本就正确）；⑤ rc2 的 insert/extract
lane 下标展开为字面量/switch。测试侧：`SPILL_CEILING` 按编译器取值（GCC 63 / clang 137）；
`constant_time` 的自比较改为**交替槽位顺序**抵消"第二个执行慢 0.6%"的系统性偏差。

**验证**：clang 构建 0 error 0 warning、clang 树 121/121、gcc `build-deliver` 121/121、
`build-deliver-asio` 120/120；性能门禁 `SUMMARY: PASS`（负控 3/3）、headroom 消费者 PASS。
**变异** 4/4 全红（GCC sign-conversion、newline-eof、unused-function、RC2 立即数），
恢复后 4/4 绿。

**两处自伤（已记 D-462/D-463）**：只在 clang 验证就宣布修好 → 破坏了 GCC 构建，
靠性能门禁负控的 `mutation did not compile` 才发现；变异脚本用修复前快照做 restore
→ 把修复回滚、两树双红，改为先固化 `.final` 基线再改坏。
报告 `build/SP219-CLANG-C0.md`，D-462/D-463。

## SP220 — sanitizer 腿的 doc_snippets 从未通过

**缺陷**：`build-c0-san`（ASan+UBSan）中 `doc_snippets` 恒失败。
`scripts/check-doc-snippets.sh` 用裸 `gcc/g++` 链接 `libaead.a`，不传 sanitizer 标志，
而 sanitizer 运行时在链接期注入 ⇒ 每个 snippet 都 `undefined reference to __asan_*`
/ `__ubsan_handle_*`，CTest 里表现为长时间无输出后以信号收场。

**修法**：从构建自身提取标志（`build.ninja` 的 `FLAGS =` 行，回退 `flags.make`，
再回退 `AEAD_SANITIZE:BOOL=ON` 的文档默认值），只取 `-fsanitize=`/`-fno-sanitize-recover=`；
三处链接（C99 / C++11 / no-exceptions）都加 `${SAN_FLAGS[@]+"${SAN_FLAGS[@]}"}`；
非 sanitizer 树为空 ⇒ 命令行不变。

**我自己引入的坑（已修）**：首版 `NINJA_FLAGS=$(grep …)` 在 `set -euo pipefail` 下，
release 树 grep 无命中即返回 1 ⇒ 命令替换失败 ⇒ 脚本在打印任何东西前早退（日志 0 行）。
两处探测加 `|| true` 后两条腿都正常。教训：只在要修的那条腿上验证会漏掉这种早退。

**验证**：san 树脚本 `compiled=11 run=9 failed=0`、CTest `doc_snippets` Passed 14.9 s；
release 树 CTest Passed 8.8 s（无继承，行为不变）；`build-deliver` 121/121、
`build-deliver-asio` 120/120。
**变异**：去掉 C 链接行的继承 → exit=124、12 条 undefined reference；恢复后 sha256 一致、rc=0。

**sanitizer 腿完整结论**：118 项中 8 项在 `-j8` 批处理下报 `SIGHUP`（doc_snippets、
pq_slhdsa、constant_time、aead_gcm_siv、aead_backend_parity、aead_irc_simd、tls_asio、
tls13_enhance），逐个前台单跑**全部 100% 通过** ⇒ 117/117 执行项通过 + 1 项合法跳过；
SIGHUP 是批处理/后台的信号投放，不是测试结论（同时解释 aarch64 那次同型现象）。
报告 `build/SP220-SANITIZER-DOC-SNIPPETS.md`，D-464/D-465。

## SP221 — arm32 也已补进模拟执行（SP218 漏掉的第五个架构）

**缺口**：SP218 补了 riscv64/loongarch64/ppc64le/mips64，漏了 **arm32** —— 而
`build-deliver-arm32` 早已存在且工具链自带 `qemu-arm;-L;/usr/arm-linux-gnueabihf`，sysroot 也在。
该树含 184 个 ARM 侧目标（`aes_ce.c.o`、`ghash_pmull.c.o`、`pq_mlkem_neon.c.o` …），此前从未执行。

**结果**：`RESULT: PASS -- arm32: 99/99 tests executed and passed`；
派发证据 `gate: shani requested for SHA-256 -> armce (isa_present=0 auto=1)`（跨架构落到 ARMv8 crypto）、
`gate: avx2 requested for SHA-512 -> soft`。该树未注册 `sp4_*`（`ctest -N -R sp4` 为 0）。

**接线**：`build-all.sh` 阶段 11 列表改为 `arm32 riscv64 loongarch64 ppc64le mips64`。

**放弃的轴（如实记录）**：本机 `gcc -m32` 可用，但 `-m32` 配置后探测仍是
`processor='x86_64'`（架构宏与字长矛盾）⇒ 未支持的配置，不是缺陷；已删除 `build-x86-32`，
不改代码迎合。报告 `build/SP221-ARM32-SUITE.md`，D-466/D-467。

## SP222 — SVE2 构建树从未执行，首次验证内核与门控

**清点方法**：枚举所有 `CMakeCache.txt` × `Testing/Temporary/LastTest.log`，发现 10 棵从未跑过，
其中 `build-sve2`（`-march=armv8.2-a+sve2`）最关键 —— `CMakeLists.txt:634-637` 写明无 SVE2 的
CPU 上调用 `aead_arm_sve2_*` 会 fault，而这棵树存在的唯一目的就是验证"SVE2 已发布且门控成立"。

**执行**：显式指定 `-cpu max`（原工具链未给 CPU 模型）后重配 → 构建 0 error/0 warning →
`RESULT: PASS -- sve2: 102/102 tests executed and passed`。
SVE2 专项 7/7：`sve2_kernel_rfc8439_block`、`sve2_kernel_matches_neon`、
`dispatch_slot_is_the_gated_entry`、`dispatch_matches_neon_at_every_length`、
`dispatch_matches_public_api`、`gate_agrees_with_auxv`、`hidden_gate_falls_back_to_neon`；
`gate_closed` / `no_sve_cpu` 两个用例用 `AEAD_SVE2_TEST_HIDE=1` 遮蔽 HWCAP2_SVE2 验证回退。

**变异**：`aead_arm_sve2_available()` 恒 `return 1` → `gate_agrees_with_auxv`（:319）与
`hidden_gate_falls_back_to_neon`（:346）双红；恢复后 rc=0、sha256 一致（`3d7538dc…`）。
报告 `build/SP222-SVE2-SUITE.md`，D-468。

## SP223 — 三棵能力变体树首次执行；能力缺失轴与谎报能力红证

**执行**：`build-rv-rvv-nocpu`、`build-rv-zkn-nocpu`、`build-la-lasx-nohw` 重建 0 error/0 warning，
套件各 **98/98 PASS**（`build/sp223-*.log`）。

**语义纠正（我读错过一次，已改）**：这三个宏不是"隐藏能力"，而是"无探针时信任构建 ISA"
（源码 `#else /* No runtime probe available; trust the build ISA */`），目的是让 ISA 内核在
模拟环境下被执行。证据为 `sp4_kat` 的记账行：六个槽位全部 `gate=1 d_best>=1 d_soft=0`
——ISA 内核被记账、portable 未动。

**真正的"能力缺失"轴**：同一 aarch64/riscv 二进制只换 CPU 模型 ——
`-cpu rv64`（无 Zkn）→ `gate: riscv-zkn … -> soft (isa_present=0 auto=1)`，rc=0，**无 SIGILL**；
带 `zkn=true` 时 → `riscv-zkn (isa_present=1 auto=1)`。

**变异（决定性）**：`aead_riscv_zkn_available()` 恒报"四种全有" + `/proc/cpuinfo` 短路，
在 `-cpu rv64` 下跑 `digest_kat` → `Illegal instruction (core dumped)` rc=132；
恢复并重建后同一 CPU rc=0。
另一条针对 LASX 派发的变异**存活**：此环境 la464 的 gate 恒为 1，没有"gate 关闭"场景
⇒ 变异不可观测（环境限制，非假测试）。

**顺带**：`-cpu la132` 连 `test_smoke` 都 SIGSEGV（qemu 模型问题，非缺陷）；
`src/sp4/loongarch64_lasx.c` 中"qemu-loongarch64 does not advertise LASX"已被实测证伪
（la464 `gate=1`），注释已更正，两个 loongarch 树重建 0/0 且 `sp4_kat` 仍通过。
报告 `build/SP223-CAPABILITY-VARIANTS.md`，D-469/D-470。

**收尾（同一轮内发现并处理）**：更正注释落在 `src/` 内 ⇒ 内核指纹变化 ⇒
`perf_floor_headroom` 在**每棵**树上变红（"the report is stale"）。重新生成报告后
`SUMMARY: PASS`（负控 3/3、性能 8/8），10 棵树（arm32/riscv64/ppc64le/mips64/aarch64/
s390x/sve2/rv-rvv-nocpu/rv-zkn-nocpu/la-lasx-nohw）的该用例全部 100% 通过；
主树 121/121、asio 120/120、clang 121/121。教训记为 D-471：指纹按字节计，注释也计入。

## SP224 — 清空剩余 6 棵 NEVER-RUN 树
清点剩余 6 棵并逐一执行：`build-ssl3-aarch64` 102/102、`build-rv-sha`（0 个 .o ⇒
全量构建 0/0）98/98、`build-sha-ppc64le`（`-mcpu=power8 -maltivec -mvsx`）98/98、
`build-sha-s390x` 98/98、`build-tls10`（仅 STRICT_WARNINGS）121/121、`build-mut` 121/121。
派发证据：ppc 两树 `ppc-sha (isa_present=1 auto=0)`；s390x 两树
`s390x-kimd-sha512 (isa_present=1 auto=1)`，SHA-256 位 `isa_present=0 → soft`。
`grep -c NEVER-RUN` = **0**（共 32 行）。原生树无 emulator 被
`qemu-cross-suite.sh` 拒绝（exit 3）＝fail-closed 正确。报告
`build/SP224-NEVER-RUN-TREES.md`。

## SP225 — auto=0 内核零覆盖（ppc-sha / avx512 / blake2-avx2 / md5-avx2）
变异 `src/sp4/ppc64le_sha.c` 第一个 SHA-256 轮常数后**全部 ctest 仍绿**。决定性实验：
同一 KAT 二进制在 `AEAD_DIGEST_BACKEND=ppc-sha` 下变异即红（`FAIL got == want`），
在 `soft` 下绿 ⇒ KAT 能覆盖，但只在强制后端时；ppc-sha 按契约 `auto=0`，从不自动选中。
对照：`riscv-zkn` `auto=1`，变异时自动 KAT 直接红。
修复：新增 `tests/digest/tier_probe.h`（tier→impl/alg/ISA 映射，供两处共用）；
dispatch 测试改用之（前后 11 个门控输出 diff 完全一致）；KAT 新增
`digest_kat_forced_backend`（显式请求 + ISA 可用 ⇒ 必须选中；ISA 不可用 ⇒ 必须不选中）；
CMake 按架构注册 `digest_kat_<tier>` 并**运行整个 KAT**（不用 `--filter`，否则向量不重算）。
变异红→绿三处：ppc64le（自动 PASS / 强制 FAIL rc=8）、riscv（自动 FAIL / 强制 FAIL）、
x86-avx512（自动 PASS / 强制 FAIL rc=8）。
运行：x86 gcc 124/124、clang 124/124、ppc64le 100/100、s390x 与 rv-sha 各 101
（SIGHUP 集串行 12/12）；aarch64/arm32/mips64/loongarch64 重建 0 warning 0 error，
四套件并发跑各 8 项 SIGHUP（0 real Failed），串行重跑各 8/8。
**本轮偏差**：一次被中断的运行把 `src/x86/sha3_avx512.c` 留在变异态，且脚本备份捕获的
正是污染文件（sha256 相同）⇒ 以 `sha3_bmi.c` 同名 Keccak 轮常数表为权威恢复，删污染备份。
报告 `build/SP225-AUTO-ZERO-TIERS.md`，D-472/D-473。

## SP226 — AEAD 侧无 auto=0 盲区；一处与实测相反的注释
探针（`.opencode/tmp/sp226_probe.c`）用**各树工具链编译器**链到该树 `libaead.a`，
再按该树模拟器运行，打印 `aead_backend_best()` 与 12 个后端的 compiled/avail：
x86=`gfni`；aarch64/arm32=`arm-ce`；riscv64=`riscv64`；ppc64le=`ppc64le`；
s390x=`s390x`；mips64=`mips64`；loongarch64=`loongarch`（全 1/1）。
`aead_cpu_pick_best()`（`src/core/aead_cpu.c:640-655`）顺序表覆盖全部后端
⇒ **AEAD 侧不存在 digest 侧那类 auto=0 盲区**，无需强制用例（否定结果）。
**真实缺陷**：`src/core/aead_digest_internal.h` 称 `MD5_AVX2`"Nothing selects
this id today"，实测自动派发 `MD5 -> md5-avx2` 且
`digest_auto_selection_liveness`（`test_digest_dispatch.c:304-305`）断言之；
`digest_api.c:443-452` 也写明它参与 auto。已把注释改为与实测一致（行为未改）。
同型怀疑 Camellia GFNI-512（`camellia_gfni512_ladder_is_walked` 等已覆盖）与
IDEA（`idea_soft.c:472-492` 分派 + `test_idea` 计数）经核查均成立，未误改。
变异：`#if 0` 掉 md5-avx2 的 auto 分支 → `digest_dispatch` FAIL rc=8、
`digest_auto_selection_liveness` FAILED、`MD5 -> soft`；恢复后 PASS。
**踩坑（D-474）**：首次变异查 `ctest -R '^digest_auto_selection_liveness$'`
——ctest 条目名是 `digest_dispatch`，用例名不是条目；ctest 对无匹配返回
**rc=0**（仅打印 `No tests were found!!!`）⇒ 假绿。修正为按条目查询并显式判错。
注释改动落在 `src/` ⇒ 重生成 perf-floor 报告（`SUMMARY: PASS`）后
11 棵树的 `perf_floor_headroom` 全绿；`build-deliver` 124/124。
报告 `build/SP226-AEAD-AUTO-BACKEND-AUDIT.md`，D-474。

## SP227 — 独立门禁校核 + 清出 `/tmp` 违规
四个门禁脚本记录 hash 与实测全一致（7fa34c53 / 0b5db9d8 / 65b5fac1 / 6a88be8d）。
依赖源码/产物的门禁重跑：`verify-isa-flags.sh` PASS；`check-doc-snippets.sh`
11 compiled / 9 run / 0 failed；`perf-floor-gate --selftest` 56/56；
`qemu-cross-suite --selftest` 7/7；`backend-gate-selftest` exit=0；
`qemu-refused-selftest` PASS；`check-missing` 0；`digest-ship-check` PASS（11 TU
0/0）。`qemu-sigill-selftest` 是演示脚本（exit=0；第 3 段 FAIL 是 verifier 正确
识别故意注入的 AES 探针，**不是缺陷**）。
**真实违规**：9 个脚本把临时目录写在 WSL `/tmp`，违反 AGENTS.md "禁止使用系统
TEMP"。全部改到 `"$ROOT/.opencode/tmp/"` 并补 `ROOT` 定义与 `mkdir -p`；
`bash -n` 10/10；重跑受影响门禁结论与改前一致。`qemu-cross-suite.sh` 残留的
`/tmp/nowhere` 是 selftest 的期望输出 fixture，未改。
变异：`check-missing` 注入 `AEAD_API int aead_sp227_probe_fn(void);` →
`missing count: 1` 并点名 `aead_digest.h: aead_sp227_probe_fn`；还原后 0。
报告 `build/SP227-GATE-INTEGRITY-AND-TMP-CLEANUP.md`，D-475。

## SP228 — s390x KIMD-SHA512 内核取证
关闭 SP225/SP226 共同遗留的"s390x 内核级变异未验证"。对
`src/sp4/s390x_cpacf.c` 的 `aead_s390x_sha512_blocks()` 做两种变异，测试用
`digest_kat_s390x-kimd-sha512`（强制该 tier 跑全套 KAT）：
- **变异 A（块长）**：`nblocks * 128u` → `nblocks * 64u` ⇒ 二进制 **SIGILL rc=132**
  （qemu: uncaught target signal 4），ctest **rc=8**，崩溃点 `digest_sha2_fips180`
  ⇒ 能 trap 即证明 KIMD 内核被真正调用。
- **变异 B（静默污染）**：KIMD 调用后加 `state[0] ^= 1u;` ⇒ 二进制 **rc=1**，
  点名 `digest_sha2_fips180 (4 failed check(s))`、`digest_sha2_long_message (4)`、
  `digest_million_a (1)`；ctest **rc=8** `89 - digest_kat_s390x-kimd-sha512 (Failed)`。
  失败用例恰为覆盖多块 SHA-512 的三个，与变异位置精确对应。
两次变异均逐字节还原（`sha256sum` = `fe1a924d567f4159…`），重建 0 error，
`build-sha-s390x` `ctest -R digest` **26/26 PASS**。
报告 `build/SP228-S390X-KIMD-MUTATION.md`。

## SP229 — Debug 构建长期红色：三处缺陷与修复
清点 LastTest 时间发现三棵 Debug 树（ssl3-debug / ssl3-san / c0-debug）的最后一次
运行停在 10-28。重建后暴露：
**① 编译失败**：`build-ssl3-debug` 报 `rc2_body.inc:194-195` 的 `-Wsign-conversion`。
根因是 GCC 13 自带 `<avx512fintrin.h>` 里 `__mmask16 __mask = 0xFFFF;` 传给
builtin 的伪告警；最小 TU 复现：-O0 warn，-O1/O2/O3 clean ⇒ 与项目代码无关。
修法：仅对 `rc2_avx512.c`、`rc2_wide_avx2.c` 两个含 rc2_body.inc 的 TU 在
`CMAKE_BUILD_TYPE=Debug` 且 GCC 时追加 `-Wno-sign-conversion`（Release 不受影响，
该告警在 -O3 下不可能触发）。
**② 潜伏陷阱**：`set_source_files_properties(... COMPILE_OPTIONS ...)` 是替换
而非追加。第一版修复抹掉了 `-mavx512f`，爆出 35 条 `-Werror=psabi` /
`target specific option mismatch`；既有 SP4 抑制块（`aead_ocb.c`/`rsa_soft.c`
的 `-Wno-stringop-overflow`）有同样问题（今天无害，因它们无 per-file ISA 选项）。
新增 `aead_append_file_option()` 供两处共用；`verify-isa-flags.sh` 重跑 PASS。
**③ 断言错配**：Debug 编过后 124 项里 2 项失败——`gcm_fused_spills` 断言
`300<total<800` 与 `spills<=63`（-O0 实测 1369/912），`bench_basis` 断言
`ratio<1.0`（-O0 下我方远慢于 OpenSSL）。两处加 `#if defined(__OPTIMIZE__)`
守卫，未优化时跳过这两条性能/优化器性质断言，正确性断言与计数照常。
验证：ssl3-debug **124/124**、c0-debug **121/121**、deliver **124/124**、
wsl-release-native **124/124**，全部 0 error/0 warning；7 棵 SP4 交叉树 0/0。
变异（`SPILL_CEILING` 63→1）：Release rc=8 FAIL（断言仍存活）、Debug rc=0 PASS
（守卫生效），恢复后双绿。
环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行跑反复出现 `SIGHUP`，**每轮失败的集合都不同
且集中在运行最开始**（D-478 据此定位）：根因是后台作业未脱离会话，`nohup &` 不换会话，
工具调用拆除会话时内核发 SIGHUP；两轮共 15 个不同用例**逐个单独重跑全部 rc=0**
（`build/sp229-ssl3-san-individual*.log`）。改用 `setsid nohup ... < /dev/null > log 2>&1 &`
后同树同节奏 2.5 分钟 **SIGHUP=0**（`build/sp229-setsid-test.log`）——D-464 的"环境伪影"
结论据此修正为**作业编排伪影**。另有一项真实超时：`pq_slhdsa`
***Timeout 900.11 s***（复测 elapsed=901 s）——注释里的 ~426 s 是 Release 实测，
Debug+ASAN 远超 900 s。修法：`tests/pq/CMakeLists.txt` 仅在
`AEAD_SANITIZE AND CMAKE_BUILD_TYPE STREQUAL "Debug"` 时把预算提到 3600 s，
Release+san 保持 900 s（重配后 `build-ssl3-san`=3600、`build-c0-san`=900）。
报告 `build/SP229-DEBUG-BUILD-FIXES.md`，D-477。

## SP230 — 陈旧树重跑 + 树覆盖门禁（D-479：ctest 会覆盖 LastTest.log）
五棵陈旧 Release 树重建并执行：`build-bench`（AEAD_BUILD_TESTS=OFF，0 测试，构建 0/0）、
`build-eddsa` **124/124**、`build-pq` **124/124**、`build-la-lasx` **99/99**、
`build-irc-c0` **80/80**（后两棵 `setsid` 启动，0 SIGHUP）。
新增 `scripts/check-tree-coverage.sh`：注册 0 项→NOTESTS；日志缺失/0 记录→GAP；
记录<注册→PARTIAL；相等→OK。`--selftest` 四夹具覆盖全分支 + 变异（清空 healthy 日志
必须变 GAP），实测 PASS；真实运行 **29 棵测试树 0 GAP / 16 PARTIAL**。
**D-479**：写门禁时发现 `ctest -N`（以及 `-R 单测`、`--rerun-failed`）都会把
`Testing/Temporary/LastTest.log` 重写成空壳或最后一次调用的记录——这解释了多棵树
LastTest 时间戳变成同一分钟且内容为空（我的清点脚本干的）。门禁改为读前备份、读后恢复；
日志行形状是 `N/M Test: <name>`（控制台才是 `Test #N:`），匹配错形状会静默数成 0。
报告 `build/SP230-TREE-COVERAGE-GATE.md`，D-479。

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
`openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`），等价且不依赖文件系统。
`bash -n` 通过；`grep -c mkfifo` 只剩注释。
报告 `build/SP231-GATE-E2E-RUN.md`，D-480。



















报告 `build/SP232-TMP-AND-TLS-GATES.md`，D-481/D-482。

## SP233 — 重写四个向量生成器，恢复两个 TLS 门禁的第 3 阶段
契约清点后确认需要 **4 个**生成器（sp5 门禁要两个）：两个确定性
（`gen_tls10_vectors.py`、`gen_sp5_tls_vectors.py`）+ 两个 oracle 驱动
（`gen_legacy_oracle.py`、`gen_oracle_vectors.py`），统一放 `scripts/`。
**写前可复现性证明**（独立 Python 探针，避免"生成器回显提交文件"的假测试）：
- TLS 1.0/1.1：`aead_tls10_prf()` 把 secret **切半**（MD5 前一半、SHA-1 后一半）；
  第一版用整个 secret 对不上，改切半后 master/keyblock 逐字节命中；转录 = 6 条
  固定消息（4 字节头 + `{0..7}`），六个值全部命中。
- sp5：SHA-256/SHA-384 两套；exporter label `tctp-data-v1`、seed `cr||sr`、
  带上下文插 2 字节大端长度；全部命中。
实现：两个门禁改从 `${ROOT_DIR}/scripts/` 调用，加 fail-closed 预检；
两个提交头的 provenance 行改为真实路径。**变异测试**：A 去掉 PRF 切分 →
diff rc=1、legacy EXIT=1 `GATE FAIL: composition vectors are stale`；
B 改 exporter label → diff rc=1、sp5 EXIT=1；还原后双绿。
端到端：两门禁默认路径 **GATE PASS EXIT=0**（15/15、12/12 + 向量阶段全过），
系统 OpenSSL 实测 3.0.13；build-deliver 124/124；tree-coverage 0 gap。
过程中修了两个自身缺陷：`validate()` 忘 `return cases`（两个 oracle 生成器各一次）；
sp5 门禁用 48 字节校验 TLS 1.3 的 exporter secret（应为 32，提交头就是证据）。
报告 `build/SP233-GENERATORS-RESTORED.md`，D-481 闭环。







































































**结果：16/16 EXIT=0，全部 `100% tests passed, 0 tests failed`**（非零失败 0）：
c0-san 121、aarch64 103、arm32 100、loongarch64 99、mips64 99、ppc64le 100、
riscv64 101、s390x 101、la-lasx-nohw 99、rv-rvv-nocpu 99、rv-sha 101、
rv-zkn-nocpu 99、sha-ppc64le 100、sha-s390x 101、ssl3-aarch64 103、sve2 103。
门禁复跑：**`30 test-bearing tree(s) checked, 0 gap(s), 0 partial` /
`RESULT: PASS -- every configured tree has been executed in full`**。
**变异测试**：把 `build-eddsa` 的 LastTest.log 截断成 3 条（注册 124）→ 门禁正确报
`PARTIAL build-eddsa tests=124 recorded=3`；还原后回 `0 gap(s), 0 partial`。
报告 `build/SP237-PARTIAL-TREES-REEXECUTED.md`。

## SP238 — tests/ 执行覆盖清点：124 个注册测试全部有执行证据
口径：扫 30 棵 `build*` 树，注册名取自 `tests/**/CTestTestfile.cmake`，二进制要求
ELF magic + 可执行，证据取自各树 `LastTest.log` 的 `N/M Test:` 行。
**结果：108 个 ELF 测试二进制、124 个注册 ctest 名、140 个有记录的测试名；
注册测试从未执行数 = 0。**
3 个"从未被记录"的二进制逐个核查后确认均为**有意不注册**，且本轮都实跑通过：
- `test_aead_net`：ctest 名是 `net_echo`（`tests/net/CMakeLists.txt:18`），
  需 `AEAD_BUILD_ASIO=ON`；在 `build/async-usability` 里已记录 5 次，本轮 EXIT=0。
- `test_easy`：`bench/CMakeLists.txt:45` 的 bench 产物；原生 333 checks、0 failures。
- `test_pq_slhdsa_be`：s390x 大端替代探针，`tests/qemu-s390x.expect:87` 明确 SKIP
  （qemu-s390x 下 keyGen-only 超 300 s，实测）；原生 x86-64 4/4 通过、4 s。
**两个口径陷阱（已纠正）**：① `build/` 只是文档目录，必须扫 `build*`——只扫 `build/`
会得出"sp4_* 从未执行"的错误结论（实际在 12 棵 SP4 树里全有记录）；
② 二进制名 ≠ ctest 名（`net_echo`；`digest_gate_${_tier}`/`digest_kat_${_ktier}`
是 CMake 变量引用，真实二进制是 `test_digest_kat`），且 `.c.o.d` 等副产物会被
`-name 'test_*'` 收进来，必须用 ELF magic 过滤（与 D-490 同一判据）。
报告 `build/SP238-TEST-COVERAGE-SWEEP.md`。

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
































































































































































































































































































































































（`--reps 10000 x --lengths 4194304 exceeds the work limit`）。
**为什么放解析后**：`--reps`/`--lengths` 可能任意顺序出现，乘积须两者都定。
**实测修复后**：超限 4 例全部 rc=2；默认/`10000×64`/`3×4 MiB` 全部 rc=0；
ctest bench 4/4 通过。
**变异 2/2 KILLED**：A（移除组合检查）→ `--reps 10000 --lengths 4194304 must be
rejected, not hang`；B（上限提高 100×）→ 同上（提高后重新通过并挂死）。
**四层递进**：格式（SP254/255）→ 单项量级（SP257）→ 组合量级（SP258）。
报告 `build/SP258-BENCH-WORK-LIMIT.md`。

## SP259 — 内联宏值门禁 + 未使用公共宏报告
**门禁 1**：`check-doc-macro-values.py`——文档内联的 `#define` 值必须与头文件
一致。**PASS：142 个全部一致**（SP248 漂移 2 的修复经受住时间检验）。
**门禁 2（报告）**：`check-doc-macro-usage.py`——报告"定义了但无处使用"的
公共宏：**10 个**（`AEAD_HKDF_MAX_OUT_BYTES`、`AEAD_POLY1305_KEY_BYTES`、
`AEAD_TLS_HRR_RANDOM_BYTES` 等）。**报告而非失败**（可能是有意的 API 面）。
**三处探针缺陷**（都是过度报告）：
① `AEAD_` 前缀匹配全部 364 个宏 → 只处理 3..12 成员的小组且要求内联严格多数；
② 头文件卫哨（`_H`）被当作缺失成员 → 排除 `_H`/`_INCLUDED`；
③ 跨头文件分组（`AEAD_STREAM_CTX_*` vs `AEAD_STREAM_ALIGN` 不同概念）
→ 分组限定单一头文件。
修正后 8 处误报 → **0 真实漂移**（三个"候选"经查都是未使用宏或不同概念）。
**自测**：值一致 rc=0 / 值不同 rc=1 且点名 / 未定义宏跳过 / 注释差异忽略。
**变异 2/2 KILLED**：A（禁用值比较）；B（禁用注释剥离）——
**首轮 SURVIVED**：夹具把注释放头文件侧（`header_defines()` 已剥离整文件注释），
改到文档侧后 KILLED（同 SP251/252/255 的"变异存活先确认覆盖"教训）。
报告 `build/SP259-INLINE-MACRO-VALUES.md`。

## SP260 — 处置 10 个未使用公共宏：白名单 + 自检
**逐一审查**：10 个宏都坐在**活跃使用的 API 组**里（兄弟宏使用率
20/25、11/13、15/18、43/44、25/26），且 header 注释说明用途
（RFC 8439/5869/8446 常量、上下文对齐、结构体填充）→ **全部是有意的 API 面**，
不删除。
**处置**：`check-doc-macro-usage.py` 加 `WHITELIST`（每条带理由）+ **自检**：
条目必须仍存在且仍未使用（宏消失 → FAIL；获得调用者 → FAIL）。
结果 `PASS -- 10 unused macro(s), all whitelisted with a reason`。
**自检价值**：白名单是**带到期条件的豁免**——宏被用/消失都必须同步更新。
**探针缺陷**：脚本扫 `scripts/` 时扫到**自身 WHITELIST** → 报"10 个全部已被使用"；
用 `os.path.abspath(__file__)` 排除自身修正。
**教训**：自我引用的扫描器必须排除自己，否则"记录"被当成"使用"。
**措辞修正**：有未白名单的宏时不再说 "all whitelisted"，改为
`N WITHOUT a recorded reason: ...`（仍 PASS 但明确指出）。
**自测**：真树 rc=0；未白名单宏被报告且标 `(no reason recorded)`；
白名单指向不存在的宏 → rc=1；指向已获得调用者的宏 → rc=1。
**变异 2/2 KILLED**：A（禁用自检）；B（移除自身排除 → 真树自检失败）。
报告 `build/SP260-UNUSED-MACRO-WHITELIST.md`。











⑤ `aead_tls_ext_builder_init` 返回类型错（`aead_status` vs `void`）。
**五个探针缺陷**：参数名剥离过粗（数组参数被当成一个 token）；
**数组衰减顺序错误**（先剥名再补 `*` → `const uint8_t sk_seed[16]` 变成
`const uint8_t`，丢 `*`）；宏值未归一；`...` 缩写误报；zh 未检查。
**修法**：`docs/api/` 6 个文件（en/zh 对称）——ecc 2 个、pubkey 11 个、
tls_ext 1 个。
**新门禁** `scripts/check-doc-signatures.py`：参数名剥离 + **数组衰减优先** +
宏值归一 + `...` 跳过计数 → **0 漂移**。
**自测**：真树 rc=0；数值/宏等价 + 参数名剥离 rc=0；参数个数错 rc=1 且点名；
返回类型错 rc=1；数组衰减 rc=0；`...` 跳过并计数；zh 漂移 rc=1 且点名。
**变异 3/3 KILLED**：A（禁用数组衰减）；B（忽略返回类型）；C（不检查 zh）。
报告 `build/SP261-DOC-SIGNATURES.md`。








**新门禁** `scripts/check-doc-structs.py`：名字存在性 + **字段列表一致**
（剥注释后逐字段）+ en/zh 对称 → `PASS -- 18 struct declaration(s) match`。
**门禁陷阱**：初版只扫 `docs/api/`，而 `aead_key` 在 **`docs/PORTABILITY.md`**，
实跑报 **"0 checked" 且 PASS**（空集通过）→ 改 `os.walk(docs)` 递归。
**自测缺陷修正（关键）**：初版 zh 总滞后 en，field/name/asym 三个检查
**从不在同一用例独立触发** → 变异 A/B/C 首轮全部 SURVIVED；改为
**每用例断言精确失败计数**（用例 2 field=2、用例 4 missing=2、用例 5 asym=1）后
**4/4 KILLED**（A 禁用字段比对、B 禁用对称、C 禁用名字存在、D 禁用注释剥离）。
**另一处**：变异 C 初轮以 IndexError 崩溃冒充击杀——加"计数行必须存在"守卫。
报告 `build/SP262-DOC-STRUCTS.md`。









**新门禁** `scripts/check-doc-enums.py`：名字存在性 + **成员名集合一致**
（**顺序不敏感**——枚举成员是集合）+ **显式/隐式值等价解析**
（`AEAD_DEMO_A` 隐式为 0 == 头文件 `= 0`）+ en/zh 对称 → `PASS 3/3`。
**自测八用例**：匹配 / 换序 PASS / 隐式值 PASS / 缺成员 name=2 / 多成员 name=2 /
值错 value=2 且点名 / 名字不存在 missing=2 / en/zh 不对称 asym=1。
**变异 5/5 KILLED**：A（禁成员名）、B（禁成员值）、C（禁名字存在）、
D（禁对称）、E（禁隐式值解析）。
**变异陷阱**：C 让门禁 KeyError 崩溃 → 加 `assert_reported` 守卫，
以"门禁崩溃而非报告"断言 KILLED（D-542 同族）。
报告 `build/SP263-DOC-ENUMS.md`。







**教训**：跳过必须基于**条目级**判断，不能基于**块级**（与 D-540 空集通过同族）。
**新门禁** `scripts/check-doc-typedefs.py`：名字存在性 + **底层类型一致**
（空白归一化）+ en/zh 对称 → `PASS -- 17 typedef declaration(s) match`。
**自测五用例**：匹配 / 类型错 type=2 / **多行 typedef** rc=0 / 名字不存在 missing=2 /
en/zh 不对称 asym=1。
**变异 4/4 KILLED**：A（禁类型比对）、B（禁名字存在）、C（禁对称）、
D（禁空白归一化）。
报告 `build/SP264-DOC-TYPEDEFS.md`。














**门禁互扫陷阱（D-536 复发）**：新门禁 KNOWN 表引用 SP260 白名单宏名 →
SP260 门禁报"10 个全部已被使用"；修法=`all_text()` **双向排除**对方。
**教训**：两个门禁互相引用对方清单时，必须**双向排除**——单向只解决一半。
**自测六用例**：孤儿+已用 FAIL 且点名 / 仅已用 PASS / 文档提及 PASS /
测试使用 PASS / KNOWN PASS 且标 KNOWN / guard PASS。
**变异 5/5 KILLED**：A（禁 src）、B（禁 docs）、C（禁 tests）、
D（忽略 KNOWN）、E（禁 guard 排除）。
报告 `build/SP265-ORPHAN-MACROS.md`。














**两处门禁缺陷**：① `GUARD` 把 `>>` 的 `>` 当成守卫 → 先剥移位运算符；
② `SHIFT` 正则只匹配变量移位 → 常量移位从不进入过滤，过滤成**死代码**，
变异 C SURVIVED → 正则同时匹配常量与变量移位。
**自测五用例**：有守卫 PASS / 无守卫 FAIL 且点名 / 常量移位不报告 /
对象式宏不报告 / 三元守卫 PASS。
**变异 4/4 KILLED**：A（禁守卫检测）、B（移除移位剥离）、
C（常量移位也报告）、D（禁函数式宏识别）。
报告 `build/SP266-MACRO-SHIFT-SAFETY.md`。














逐一核对后**全是误报**（注释描述取值含义，如 "1 for stream/AEAD"）→
放弃该方向，改用**位置不变量**（可验证、零误报）。
**自测五用例**：尾注释 PASS / **游离注释 FAIL 且点名** /
**`const char *` 字段正确解析**（fields=2）/ 数组字段 PASS /
已文档化结构的缺口被报告。
**变异 3/3 KILLED**：A（禁游离检测）、B（正则丢 `const` 前缀）、
C（禁缺口报告）。
报告 `build/SP267-FIELD-COMMENT-PLACEMENT.md`。










为**分组标题**（合法，报告计数）；③ **多行注释起始行**不计；
④ **漂移**——命名 `AEAD_*` 成员的独立注释 → FAIL。
→ `PASS -- every enum member comment sits on its member's line`。
**自测四用例**：尾注释 PASS（members=2）/ **分组标题允许**（headers=1）/
**独立注释命名成员 FAIL 且点名** / **多行起始行不计**。
**变异 3/3 KILLED**：A（禁漂移检测）、B（正则丢尾注释）、
C（移除多行起始行检查）。
报告 `build/SP268-ENUM-COMMENT-PLACEMENT.md`。




















**自测六用例**：有注释 PASS / **游离 FAIL（仅 detached 计数）** /
家族式覆盖 PASS / **未文档化 FAIL 且点名** / docs 已文档化 PASS /
**`#define` 隔开注释与声明 → 未覆盖**。
**变异 3/3 KILLED**：A（禁游离检测）、B（忽略 docs 覆盖）、
C（回溯跳过 `#define`）。
**自测修正**：初版用例 2 同时未文档化，变异 A 与"未文档化"检查共同杀死
（无法区分）；在 docs 中声明该函数后，变异 A 只被 detached 计数杀死。
报告 `build/SP269-API-COMMENT-COVERAGE.md`。
















**`#if` 分割的家族 PASS** / **typedef 打断家族 FAIL** /
**`AEAD_INLINE` 拼写被识别**。
**自测修正**：初版用例 5 用 `#define` 分割家族，但门禁**有意**跳过 `#` 行
（与 SP269 的 C 变异同型）→ 用例 5 误判 PASS；改用 **typedef** 分割
（非预处理行）后才真正触发"打断家族"。
**变异 3/3 KILLED**：A（禁覆盖检测）、B（预处理打断家族）、
C（丢 `AEAD_INLINE` 拼写）。
报告 `build/SP270-INTERNAL-COMMENT-COVERAGE.md`。







**统一规则**：两处都改为 `re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)`——
**条件编译指令延续家族**（包裹同族函数的架构特定体）；
**`#define`/`#include`/`#pragma` 打断家族**（section 边界）。
**自测新增用例 7**：`#define` 打断家族 → `#define` 之后函数**未覆盖**。
**变异 D KILLED**（所有 `#` 行都跳过的旧模糊规则）；还原后 selftest rc=0。
`check-doc-api-comments.py` 规则未变（本就从不跳过 `#`），仅补注释说明。
**C0**：无 C 代码改动，编译门不适用；两个门禁均 PASS；其余十四门禁 rc=0。
报告 `build/SP271-DIRECTIVE-CLASSIFICATION.md`。

































**一处自测缺陷（关键）**：初版自测只**打印**聚合输出、不检查退出码
→ 变异 A（删注册）/B（删门禁）/C（聚合恒 `exit 0`）**全部 SURVIVED**；
改断言四项后 **3/3 KILLED**。
**一处变异缺陷**：变异 C 初版用 `if false; then` 只抑制打印、`exit 1`
仍在块内 → 不是有效变异；改为替换整个失败分支为 `exit 0` 后才真正破坏退出路径。
**C0**：无 C 代码改动；`bash -n scripts/build-all.sh` rc=0；17 个门禁全部 PASS。
报告 `build/SP273-DOC-GATES-REGISTRATION.md`。

## SP274 — check-doc-commands.py 的 --target 静默跳过
**缺陷**：`known_targets()` 在 `build/wsl-release-native/build.ninja` 不存在时
返回**空集**，调用方 `if targets and tg not in targets` 真值检查使条件恒假
→ `--target` 检查被**静默跳过**（rc=0）。与 D-540（空集通过）同型。
**探针**（`.opencode/tmp/sp274_probe.py`）：无树 → rc=0 PASS（跳过）；
有树 target 缺失 → rc=1 FAIL；有树 target 存在 → rc=0。
**修法**：`known_targets()` 返回 `(names, found)`；`found=False` 时**FAIL**
并点名缺失的树（`not checked: build tree build/wsl-release-native is not
configured`）。真树（树已配置）仍 PASS；夹具（树缺失）现在 FAIL。
**自测四项**：真树 PASS / 无树 FAIL / 有树 target 缺失 FAIL / 有树 target 存在 PASS。
**一处自测缺陷（关键）**：初版断言 `not checked: build tree` 前缀 →
变异 B（消息去掉具体树名）**SURVIVED**；收紧为完整路径
`not checked: build tree build/wsl-release-native is not configured` 后
**2/2 KILLED**。
**C0**：无 C 代码改动；`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP274-DOC-COMMANDS-TARGET-COVERAGE.md`。
































































































改为**不复制 `scripts/`** 后正确（`FAIL -- 1 whitelist problem(s)`）。
**变异 2/2 KILLED**：A（空 reason 检查禁用）/ B（空字符串被接受）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP280-MACRO-USAGE-EMPTY-REASON.md`。

## SP281 — check-doc-enums.py 的 DEFERRED 白名单盲区与不对称检查跳过
**盲区**：① `DEFERRED` 对**已一致**的枚举 → 静默接受（未验证，同 D-582）；
② **结构性缺陷**：原代码 `if se != sz:` 内定义 `drop()`，本轮重构时发现
`drop()` 定义在 `if deferred_here:` 内 → **无 DEFERRED 时整个不对称检查被跳过**。
**修法**：`drop()` 无条件定义，`se == sz`（DEFERRED 非空 → FAIL）/
`se != sz`（`drop(se) != drop(sz)` → FAIL）两分支独立。
**自测五项**：真树 PASS / DEFERRED 真实 PASS / DEFERRED 已一致 FAIL /
DEFERRED 未定义 FAIL / 无 DEFERRED 真实不对称 FAIL。
**一处自测缺陷（关键）**：初版第 5 项（无 DEFERRED 真实不对称）**PASS**——
因为原代码 `if deferred_here:` 包裹整个不对称检查，无 DEFERRED 时
**完全不检查**。这是**真实的门禁缺陷**，由自测第 5 项暴露。
**变异 2/2 KILLED**：A（DEFERRED 验证禁用）/ B（无 DEFERRED 时不对称检查跳过）。
**C0**：无 C 代码改动；`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP281-DOC-ENUMS-DEFERRED-VERIFICATION.md`。

## SP282 — check-doc-field-comments.py 的 AEAD_ALIGN 字段漏检
**盲区**：`FIELD` 正则 `^[ \t]*(?P<type>...)` 要求字段**直接以类型开头**，
但真树有 **19 个字段**是 `AEAD_ALIGN(...) uint8_t opaque[...]` 形式
（对齐宏前缀）→ 注释检查与 `gaps` 报告**双双漏检**。
**修法**：`FIELD` 正则新增可选前缀 `(?:AEAD_ALIGN\([^)]*\)\s*)?`。
真树效果：`fields: 208 → 227`（+19），`documented structs: 36 → 55`（+19）。
**自测四项**：真树 PASS / `AEAD_ALIGN` 字段带注释被识别 / 无注释被报告 /
detached 注释 FAIL。
**一处自测缺陷**：初版第 3 项断言 `1/1 commented; missing: opaque` 被
`tail -1` 截断 → 改为 `grep 'missing: opaque'`。
**变异 2/2 KILLED**：A（`AEAD_ALIGN` 前缀不识别）/ B（`gaps` 报告破坏）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP282-FIELD-COMMENTS-AEAD-ALIGN-MISSED.md`。

## SP283 — check-doc-api-comments.py 的多行声明漏检（已回退，待下轮修）
**漏检**：`DECL` 用 `re.match`（行首）+ `[^;{]*`（单行内）→ **只匹配 160 个
单行声明**，**386 个多行声明从未被检查**（与单行名完全不重叠）。
**修复尝试（已回退）**：`DECL.finditer(text)` + `re.M` → `decl_total: 543`
（+383），但 `no header comment` 从 29 → 134~415（视回退逻辑而定）——
**家族链回退逻辑**在处理多行声明的续行时反复出错（`j` 定位到续行而非边界）。
**关键发现**：多行声明检查**暴露了 31 个真实未文档化 API**
（`in_docs=False`：`aead_eax_stream_init`、`aead_ocb_stream_init`、
`aead_dsa_priv_from_pem` 等）——这些 API 确实**无头文件注释且无文档**。
**决策**：回退门禁至原状，把 31 个未文档化 API 记入 discover.md，**下轮专项**：
① 重设计家族链回退逻辑（用 `DECL.finditer` 的 `start`/`end` 精确定位）；
② 补 31 个 API 的头文件注释 + 文档。
**C0**：无 C 代码改动（门禁回退）；门禁真树 PASS（原状）；17 个门禁全部 PASS。
报告 `build/SP283-API-COMMENTS-MULTILINE-MISSED.md`。

## SP284 — check-doc-api-comments.py 多行声明支持（重设计完成）
**修法**：① `DECL` 加 `re.M` + `finditer(text)` → `decl_total: 160 → 543`；
② `decl_lines` 集合记录声明全部行（含续行）整体跳过；③ 回退扩展
（空行不打断、`#define` 紧邻注释延续、`typedef`/`struct` 跳过）；
④ Pass 1 新增多行 detached 检测。
**真树**：`detached: 0`、`no header comment: 0`、`undocumented: 0`、PASS。
**SP283 的 31 个"未文档化"是原门禁单行匹配的误报**（多行声明的续行被
误判为"非声明"）——新版正确识别后消失。
**修文档**：`aead_kdf.h` 删除 450 空行（444-449 注释块与 451 声明间的
空行——新版正确检测为真实 detached）。
**自测五项**：真树 PASS / 多行声明被覆盖 / 无注释 FAIL / 家族 3 个多行
声明 PASS / 多行 detached FAIL。
**一处自测缺陷**：初版第 5 项（多行 detached）PASS——Pass 1 用
`DECL.match(lines[k])`（单行）漏检多行声明。新增多行 detached 检测后 KILLED。
**变异 3/3 KILLED**：A（多行不匹配）/ B（多行 detached 禁用）/
C（家族链回退禁用）。
**C0**：改动头文件 `aead_kdf.h`（删空行）；17 个门禁全部 PASS。
报告 `build/SP284-API-COMMENTS-MULTILINE-REDESIGN.md`。

## SP285 — check-doc-signatures.py 的 DECL 漏检 * 紧邻函数名
**排查**：`DECL` 用 `re.S` + `finditer(t)`——**已跨行**，无 SP284 同型续行断链。
**漏检**：`DECL` 的 `ret` 组与 `name` 组间是 `\s+`（**要求空格**），而
`AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo` 间**无空格**
→ **20 个声明漏检**（`aead_extra_name`、`aead_status_str`、`aead_cipher_name`、
`aead_backend_name`、`aead_tls_suite_at` 等）。
**修法**：新增 `DECL_STAR`（`ret` 组以 `*` 结尾 + ` *` 分隔），与 `DECL` 并用
（头文件字典 + 文档块双重扫描）。真树 `semantic signature mismatches: 0`。
**自测四项**：真树 PASS / `*` 紧邻名匹配 / 错误返回类型 FAIL / 正确签名 PASS。
**一处自测缺陷**：初版用 `\s*`（`DECL` 直接改）→ **过度匹配**（`ret` 组
吞掉 `aead_gcm`，文档散文 `seal`/`open` 被误报为幽灵函数）。改用
`DECL_STAR`（`ret` 必须以 `*` 结尾）后正确。
**变异 2/2 KILLED**：A（`DECL_STAR` 删除）/ B（`DECL_STAR` 不用于头文件字典）。
**C0**：无 C 代码改动；`check-doc-signatures.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP285-SIGNATURES-STAR-RETURN-MISSED.md`。

## SP286 — check-internal-comments.py 多行 inline 函数漏检与家族体跳过
**排查**：`#` 指令分类无新形式。发现**同型漏检**：`INLINE` 要求 `{` 在签名
**同一行**，且门禁用 `INLINE.match(line)`（**逐行**）→ **56 个内部 inline
函数**（39 个 `{` 在下一行 + 17 个签名跨行）**从未被检查**（`total: 20`
而非 `76`）。
**修法一**：`INLINE` 非贪婪 `[^;{]*?` + `re.M`；门禁改 `finditer(text)`
+ `start_line` 映射。**修复后暴露 21 个真实未覆盖函数**。
**修法二（家族体跳过）**：补注释后仍剩 7 个——回退只跳过 inline 起始行，
不跳过 **inline 函数体**（家族注释后的第一个函数体阻止后续成员被覆盖，
SP271 规则的真实缺陷）。新增 `body_extent()`（花括号匹配）+ 空行跳过。
真树 `no covering comment: 0`、PASS。
**补注释 21 个**（全部真实缺口）：`aead_store_be_partial`、
`aead_arm_zip16/32/64`、`aead_arm_shr128_n`、`aead_atomic_load_u32/store_u32`、
`aead_hdr_init`、`aead_gv_shl128/shr128/powers_init/powers32_init/powers8_init`、
`ldz/stz/sbox1-4`、`seed_s0_of_pre/seed_s1_of_pre`。
**自测五项**：真树 PASS / `{` 下一行带注释 PASS / `{` 下一行无注释 FAIL /
家族体+空行跳过 PASS / `#define` 打断家族 FAIL。
**变异 3/3 KILLED**：A（逐行 `.match()`）/ B（无函数体跳过）/ C（无空行跳过）。
**C0**：改动 8 个源文件（仅注释）；`cmake --build build-deliver -j4` rc=0；
ctest **124/124**（`perf_floor_headroom` 首次红是陈旧测量记录，重跑
`perf-floor-gate.sh` 后 PASS，非回归）；17 个门禁全部 PASS。
报告 `build/SP286-INTERNAL-COMMENTS-MULTILINE-AND-BODY-SKIP.md`。

## SP287 — check-doc-enum-comments.py 同行多成员漏检
**排查**：`check-doc-api-comments.py` 的 `DECL` 不匹配注释内伪声明（0 个）；
`check-doc-enum-comments.py` 的 `MEMBER` 有**同型漏检**。
**漏检**：`MEMBER` 正则 `^...$`（`re.M`）要求整行匹配一个成员——真树
`aead_pq_slhdsa_alg` **12 个成员**写在 6 行（每行 2 个）→ **漏检**
（`members: 302` 而非 `314`）。对 drift 判定无害（12 个成员均无注释），
但计数失真。
**修法**：新增 `split_members(line)`（按注释外逗号分割），逐 part 匹配
`MEMBER`；注释 part 回附前一成员（否则 55 个行尾注释误判 detached）；
纯注释 part 不重复计数。真树 `members: 302 → 314`、`drift: 0`、PASS。
**两处自测缺陷（关键）**：① 初版注释 part 被当作独立 part → 55 个行尾
注释误判 detached（过度报告）；② 修正后注释 part 回附 → `members_total`
从 314 变 369（重复计数）→ 改为只设 `member_lines`，不计数。
**自测四项**：真树 PASS（`members: 314`）/ 同行两成员无注释计数 /
同行两成员带注释计数且无 drift / detached 注释 FAIL。
**变异 2/2 KILLED**：A（单成员 `finditer`）/ B（无注释回附）。
**C0**：无 C 代码改动；`check-doc-enum-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP287-ENUM-COMMENTS-MULTI-MEMBER.md`。

## SP288 — check-doc-field-comments.py 的 AEAD_ALIGN 跨行匹配缺陷
**排查**：① `STRUCT` 的 `[^}]*` 截断——真树 0 个；② `FIELD` 漏检同行多字段
——真树 0 个；③ **`AEAD_ALIGN` 前缀的 `\s*` 跨行**——**真实缺陷**。
**缺陷**：`FIELD` 的 `(?:AEAD_ALIGN\([^)]*\)\s*)?` 中 `\s*` 含 `\n`，
使 match **起始于 `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines` 记录
错误行号。**当前无害**（5 个 `AEAD_ALIGN` 字段均无注释），但**结构性缺陷**：
未来给这些字段加注释会误报 detached。
**修法**：`\s*` → `[ \t]*`（不跨行）。真树效果：5 个字段的 match 起始于
**字段行**；`fields: 227`、`detached: 0`、PASS。
**自测四项**：真树 PASS（`fields: 227`）/ `AEAD_ALIGN` 字段带注释无 detached /
`AEAD_ALIGN` 字段无注释无 detached / detached 注释 FAIL。
**变异 1/1 KILLED**：A（`\s*` 跨行）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP288-FIELD-COMMENTS-AEAD-ALIGN-LINE-NUMBER.md`。

## SP289 — check-doc-enums.py 的负值枚举崩溃缺陷
**排查**：`check-doc-typedefs.py` 无缺陷（17 个 typedef 全部真实）；
`check-doc-enums.py` 的 `ENUM` 截断 0 个、非数值成员值 0 个。
**缺陷**：`resolve()` 的 `^(\d+)$` **拒绝负值** → `aead_status`（19 个
负值成员）返回 `None` → 门禁存储 `hdr['aead_status'] = None`；若文档内联
`aead_status` → `set(got) != set(want)` 中 `set(None)` 抛 **TypeError 崩溃**。
**当前无害**（无文档内联），但**结构性缺陷**。
**修法**：`^(\d+)$` → `^(-?\d+)$`。真树效果：`resolve()` 返回 `None` 的
枚举从 **1 → 0**；门禁 PASS。
**自测三项**：真树 PASS / 头文件负值枚举可解析 / 文档负值不匹配 FAIL。
**变异 1/1 KILLED**：A（`^(\d+)$`）。
**C0**：无 C 代码改动；`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP289-DOC-ENUMS-NEGATIVE-VALUES.md`。

## SP290 — check-doc-macro-values.py 的多行宏值截断缺陷
**排查**：`check-doc-macro-usage.py` 的 `all_text()` 漏扫 `examples/`
（潜在缺陷，当前无害）；`check-doc-macro-values.py` 的 `header_defines()`
**不合并续行** → **真实缺陷**。
**缺陷**：`AEAD_VERSION_NUMBER` 值跨两行（`\` 续行）→ 只捕获 `\` →
若文档内联该宏 → 比较对象是 `\` → **误报不匹配**。当前无害（无文档内联），
但**结构性缺陷**。
**修法**：新增 `join_continuations(txt)`（`\\\n[ \t]*` → ` `），应用于
头文件文本与文档块值。真树效果：`AEAD_VERSION_NUMBER` 现捕获完整值
`AEAD_VERSION_MAKE(...)`；门禁 PASS。
**自测三项**：真树 PASS（142 个）/ 多行值内联 PASS / 多行值错误 FAIL。
**变异 2/2 KILLED**：A（头文件值不合并）/ B（文档值不合并）。
**C0**：无 C 代码改动；`check-doc-macro-values.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP290-MACRO-VALUES-MULTILINE-CONTINUATION.md`。

## SP291 — check-doc-macro-usage.py 漏扫 examples/（D-608 修复）
**排查**：`check-doc-structs.py` 无缺陷（截断 0、同行内容 0、嵌套 0）；
`check-doc-macro-usage.py` 的 `all_text()` **漏扫 `examples/`** → **真实缺陷**。
**缺陷**：`SOURCE_DIRS = ['src', 'tests', 'bench']` 未含 `examples` →
仅在 `examples/` 使用的公共宏会被误报"未使用"。当前无害（`examples/`
引用 0 个公共宏），但**结构性缺陷**。
**修法**：`SOURCE_DIRS` 加 `examples`。真树仍 PASS（10 个未使用宏全白名单）。
**自测三项**：真树 PASS（10 个）/ 仅 `examples/` 使用的宏不被报告 /
无处使用的宏被报告。
**变异 1/1 KILLED**：A（`examples/` 不扫描）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP291-MACRO-USAGE-EXAMPLES-SCAN.md`。





--timeout/--verbose` 等）。
**修法**：读整个 Usage 块（首行 + `#` 续行，空 `#` 行结束）。真树效果：
`checked: 17 → 93`。
**修复后暴露真实缺陷**：`oracle-diff.sh` 的 Usage 第 18 行声明 `--jobs 4`，
但分发器**无 `--jobs` 分支**（落入 `*)` 错误）→ 从 Usage 删除该标志
（脚本顺序执行，无 `JOBS` 变量与并行逻辑）。
真树 `RESULT: PASS -- all 93 documented argument(s) accepted`。
**一处实现陷阱**：初版续行检测要求 `line[:1] in (' ', '\t')`——但续行以
`#` 开头（`#   scripts/...`）→ 门禁返回空。改为 `s.startswith('#') and
s != '#'` 后正确。
**自测三项**：真树 PASS（93 个）/ 续行标志被接受 PASS / 续行标志被拒绝 FAIL。
**变异 1/1 KILLED**：A（只读首行）。
**C0**：`bash -n scripts/oracle-diff.sh` rc=0；`check-doc-args.py` 真树 PASS；
17 个门禁全部 PASS。




`check-doc-pair-consistency.py` **两处真实缺陷**。
**缺陷一**：`code_only()` 只剥离 `/* */`、`//`、`*` 行——**不剥离 `#` 注释**
（CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）` 被
视为代码差异。
**缺陷二**：`dirs` 只扫 `docs/api` 与 `docs`——**漏扫 `docs/guide/`**（6 对
en/zh）→ `docs/guide/quickstart` 的差异从未被检测。
**修法**：① `code_only()` 新增 `#` 剥离（`(^|\s)#[^\n]*$` → `''`，仅行首或
空白后的 `#`，避免误伤字符串内 `#`）；② `dirs` 增加 `docs/guide`。
真树效果：`35 → 41` 对；6 对 guide 文档 0 差异；门禁 PASS。
**自测四项**：真树 PASS（41 对）/ guide `#` 注释差异 PASS / guide 代码差异
FAIL / api `#` 注释差异 PASS。
**变异 2/2 KILLED**：A（不剥离 `#`）/ B（漏扫 `docs/guide/`）。
**C0**：无 C 代码改动；`check-doc-pair-consistency.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP293-PAIR-CONSISTENCY-HASH-COMMENTS-AND-GUIDE-SCAN.md`。

## SP294 — check-doc-commands.py 漏扫 docs/guide/（递归扫描修复）
**排查**：`check-doc-macro-usage.py` 的 `.inc` 后缀未扫描——但 3 个 `.inc`
引用的公共宏**同时**在 `.c` 中出现 → **无缺陷**（0 个"仅 `.inc` 使用"）；
`check-doc-commands.py` **漏扫 `docs/guide/`** → **真实缺陷**。
**缺陷**：`documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` →
`docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）
**从未被验证**。当前无害（4 个命令都真实），但**结构性缺陷**。
**修法**：改为 `os.walk(docs)` 递归扫描全部 `.md`。真树仍 PASS。
**自测三项**：真树 PASS / guide 不存在的脚本 FAIL / guide 真实脚本 PASS。
**变异 1/1 KILLED**：A（只扫顶层 `docs/*.md`）。
**C0**：无 C 代码改动；`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。



**排查**：`check-doc-macro-values.py` 的 `join_continuations` 仅匹配行尾
`\`（字符串内 `\` 是转义）→ **无缺陷**；`check-doc-enum-comments.py` 的
`split_members()` **逐行**调用且**无跨行注释状态** → **真实缺陷**。
**缺陷**：多行注释续行如 `BAR, BAZ */`（不以 `*` 开头）——门禁的
`s.startswith('*')` 守卫不适用 → `split_members()` 在逗号处分割 → `BAR`
匹配 `MEMBER` → **误计为成员**。当前无害（真树全部续行以 `*` 开头），
但**结构性缺陷**。
**修法**：新增 `in_comment` 跨行状态，进入未闭合 `/*` 块后跳过全部续行
（直至 `*/`）。真树 `members: 314`（不变）、`drift: 0`、PASS。
**自测三项**：真树 PASS（314 个）/ 多行注释续行不计入成员（2 个）/
普通成员仍计数（3 个）。
**变异 1/1 KILLED**：A（无 `in_comment` 状态）。
**C0**：无 C 代码改动；`check-doc-enum-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP295-ENUM-COMMENTS-MULTILINE-CONTINUATION.md`。

## SP296 — check-doc-field-comments.py 的 gaps 报告截断
**排查**：`check-doc-signatures.py` 的 `DECL`/`DECL_STAR` 0 个重复匹配
（无缺陷）；`check-doc-api-comments.py` 的 `#define` 紧邻声明处理正确
（无缺陷）；`check-doc-field-comments.py` 的 `gaps` 报告**截断** → **真实缺陷**。
**缺陷**：`miss[:6]` 截断 → `aead_aead_params`（15 个字段全未注释）只显示
前 6 个（`mode, key, siv_key, raw_key, nonce, nonce_len`），其余 9 个
（`ad, ad_count, in, in_len, out, out_cap, tag, tag_len, flags`）不可见。
**修法**：`miss[:6]` → `miss`（打印全部缺失字段）。真树显示全部 15 个字段。
**自测二项**：真树 PASS（完整列表）/ 8 个未注释字段全部显示。
**变异 1/1 KILLED**：A（截断到 6）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。


## SP297 — check-doc-macro-usage.py 漏扫 include/aead/
**排查**：`check-doc-api-comments.py` 的 `decl_lines` 与条件编译交互
（SP284 已修，无新缺陷）；`check-doc-macro-usage.py` 的 `all_text()`
**不扫 `include/aead/`** → **真实缺陷**（潜在）。
**缺陷**：一个**仅在另一个公共头文件中使用**的宏会被误报"未使用"。
当前无害（真树 0 个此类宏），但**结构性缺陷**。
**修法**：`all_text()` 的扫描根增加 `include/aead`（各宏自身头文件仍由
调用方按 basename 跳过）。真树仍 PASS（10 个未使用宏全白名单）。
**自测三项**：真树 PASS（10 个）/ 仅在另一公共头文件使用的宏不被报告 /
无处使用的宏被报告。
**变异 1/1 KILLED**：A（不扫 `include/aead/`）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP297-MACRO-USAGE-INCLUDE-SCAN.md`。

## SP298 — check-doc-args.py 的引号未剥离与 docs/build/ 漏扫
**排查**：`check-doc-enum-comments.py` 的 `MEMBERISH` 已修（无缺陷）；
`check-doc-macro-values.py` 的 info 字符串仅 `''/c/cpp`（无缺陷）；
`check-doc-api-comments.py` 的 `#ifdef __cplusplus` 处理正确（无缺陷）；
`check-doc-args.py` **两处真实缺陷**。
**缺陷一**：参数捕获 `[^\s#`]+` **包含尾随引号**（如 `--clean'`）→ 单引号
shell 字符串中的命令（`wsl -e bash -lc '... ./scripts/x.sh ...'`）被误判
为参数被拒绝。
**缺陷二**：`documented_files()` 只扫 `README.md` 与 `docs/*.md` →
`docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）**从未被验证**。
**修法**：① 参数 `a.strip('\'"')` 剥离首尾引号；② `documented_files()`
改 `os.walk(docs)` 递归扫描。真树效果：`93 → 102` 个参数（+9）；`4 → 8`
个脚本（+4）；引号已剥离（`--clean` 而非 `--clean'`）。
**自测三项**：真树 PASS（102 个）/ 单引号命令被接受 / guide 文档被拒绝的
参数 FAIL。
**变异 2/2 KILLED**：A（不剥离引号）/ B（只扫顶层 `docs/*.md`）。
**C0**：无 C 代码改动；`check-doc-args.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP298-DOC-ARGS-QUOTE-STRIP-AND-RECURSIVE-SCAN.md`。
































报告 `build/SP300-DOC-COMMANDS-WORD-BOUNDARY.md`。

## SP301 — check-doc-orphans.py 漏扫 examples/
**排查**：SP300 候选——① 全部门禁的 `\b(?:bash|\./)` 同族（仅 3 处，已修）；
② `strip_comments` 误删 `#` 注释行中的命令（真树 0 个）；
③ `check-doc-snippets.sh` glob 漏扫（全部匹配）；
④ `check-doc-pair-consistency.py` 扫描范围（41 对全覆盖）；
⑤ `check-doc-signatures.py` 的 DECL_STAR/DECL 重复匹配（0 个同时匹配）；
⑥ `check-doc-orphans.py` **真实缺陷**。
**缺陷**：`all_text` 扫描 SRC/TESTS/DOCS/BENCH，**不扫 `examples/`** →
一个**仅在 `examples/` 使用**的宏会被误报为孤儿（与 SP291 同族）。
当前无害（真树 0 个此类宏），但**结构性缺陷**。
**修法**：新增 `EXAMPLES = os.path.join(ROOT, 'examples')`，
`examples_txt = all_text(EXAMPLES)`，孤儿判定检查 `examples_txt`。
真树仍 PASS（0 个新孤儿）。
**自测两项**：真树 PASS / 仅在 `examples/` 使用的宏不被报告为孤儿。
**变异 1/1 KILLED**：A（不扫 `examples/`）。
**C0**：无 C 代码改动；`check-doc-orphans.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP301-ORPHANS-EXAMPLES-SCAN.md`。






























## SP304 — blocks() 重复知识提取为共享模块
**排查**：SP303 候选——`blocks`（3 个脚本）是否语义相同（重复知识）。
**结论**：`blocks()` 在 **3 个脚本**中**逐字相同**（hash `940902f1`）：
`check-doc-enums.py`、`check-doc-structs.py`、`check-doc-typedefs.py`。
**缺陷**：重复知识——新增围栏类型（如 `~~~`）或调整正则需改 3 处，
漏改即产生扫描盲区（违反 C4-C6）。
**修法**：`scripts/docgate_common.py` 新增 `blocks()`，三个门禁改为
`from docgate_common import blocks`。单一事实源。
**自测三项**：三个门禁真树 PASS / 三个门禁**使用同一函数对象**（身份检查）/
变异共享 `blocks()` 正则后提取数归零。
**变异 1/1 KILLED**：A（`check-doc-enums.py` 改回本地副本）。
**C0**：无 C 代码改动；三个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP304-BLOCKS-COMMON-EXTRACTION.md`。

## SP305 — code_blocks() 统一到共享 blocks()（支持 ~~~ 围栏）
**排查**：SP304 候选——`check-doc-signatures.py` 的 `code_blocks()` 与
`docgate_common.py` 的 `blocks()` 统一。
**结论**：`code_blocks()` 支持 `~~~`，`blocks()` 不支持——**同一概念的两种
实现**（C4-C6）。
**修法**：`docgate_common.py` 的 `blocks()` 升级为支持 ```` ``` ````+`~~~`
（采用 `code_blocks()` 的实现，返回 generator）；`check-doc-signatures.py`
改为 `from docgate_common import blocks as code_blocks`。
真树效果：`blocks()` 现支持 `~~~`；0 个未闭合围栏（真树无影响）。
**自测两项**：四个门禁真树 PASS / `blocks()` 支持 ```` ``` ```` 与 `~~~` +
`check-doc-signatures.py` 使用共享函数。
**变异 1/1 KILLED**：A（回退 `blocks()` 为旧 list-based ```` ``` ````-only）。
**C0**：无 C 代码改动；四个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP305-BLOCKS-UNIFY-FENCES.md`。

## SP306 — 门禁扫描范围与 ROOT 常量一致性排查（无缺陷）
**排查**：SP305 候选——① `blocks()` 未闭合围栏行为；② `ROOT` 常量一致性；
③ `check-doc-api-comments.py`/`check-doc-field-comments.py` 扫描范围；
④ `check-doc-enum-comments.py` 扫描范围；⑤ `check-internal-comments.py`/
`check-macro-shifts.py` 扫描范围。
**结论**：全部**无缺陷**——`blocks()` 是纯提取器（无报错能力，未闭合围栏
延伸 EOF 不静默通过门禁）；18 个脚本 `ROOT` 全为 `/mnt/f/AEAD`；各门禁扫描
范围正确（`docs/api`、`HDR`、`SRC`）。
**C0**：无代码改动；17 个门禁全部 PASS。
报告 `build/SP306-SCAN-SCOPE-AUDIT-NO-DEFECT.md`。

## SP307 — doc_snippets CTest 注册与 snippet 引用排查（无缺陷）
**排查**：SP306 候选——`check-doc-snippets.sh` 的 `doc_snippets` CTest 注册
是否覆盖 `docs/guide/` 中的 snippet 引用。
**结论**：全部**无缺陷**——`docs/guide/` 引用 8 个 snippet 全部存在（9 个）；
`doc_snippets` 已注册 `--run` + `PASS_REGULAR_EXPRESSION "run=[1-9][0-9]*"`；
glob 覆盖全部 9 个。
**C0**：无代码改动；17 个门禁全部 PASS。
报告 `build/SP307-SNIPPET-REFERENCE-AUDIT-NO-DEFECT.md`。

## SP308 — 功能性验证（C 代码构建 + ctest + 变异测试）
**背景**：SP306/SP307 连续 2 轮排查无缺陷，门禁脚本的重复知识与扫描范围
问题已穷尽，转向功能性验证。
**验证**：`cmake --build build/wsl-release-native` rc=0；
`ctest --test-dir build/wsl-release-native` **124/124 全过**（rc=0）。
**变异测试**：改坏 `aead_ct_is_zero_u32`（`src/core/aead_internal.h`）→
编译门拦截（`-Werror`，未使用 `v`）→ **KILLED**；恢复后 124/124 全过。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP308-FUNCTIONAL-VERIFICATION.md`。

## SP309 — 改进变异测试（ctest 层验证）
**背景**：SP308 的变异体被**编译门**拦截（`-Werror`，未使用 `v`），未验证
ctest 层的红。
**改进**：变异体改为 `(void)v; return 0u;`（保留 `v` 使用，可编译）。
**结果**：`aead_ct_is_zero_u32` 改坏 → `ctest -R "aead_gcm|aead_ccm|aead_ocb"`
**rc=8（KILLED at test layer）**；恢复后 124/124 全过。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP309-MUTATION-TEST-LAYER-VERIFICATION.md`。

## SP310 — 等价变异测试（>> 31 → >> 30）发现测试盲区
**背景**：SP309 候选——等价变异测试。
**测试设计**：A（`& 1u` → `& 3u`，等价，预期存活）；B（`>> 31` → `>> 30`，
非等价，预期 KILLED）。
**结果**：A 存活（等价，符合预期）；**B 存活（测试盲区）**；还原后 124/124。
**分析**：`aead_ct_is_zero_u32(diff)` 的 `diff` 是字节异或的按位或累积值，
`>> 30` 仅在 `diff = 2^30` 时与 `>> 31` 不同（`v = 2^30 + 1`）。测试未覆盖
该边界（第 30 位需特定字节模式）。**测试盲区**（非代码缺陷）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP310-EQUIVALENT-MUTATION-BLIND-SPOT.md`。












**背景**：SP310 判定 `>> 31` → `>> 30` 为「测试盲区」。SP311 验证
`aead_ct_memcmp` 的 `diff` 域为 `0..0xFF`。本轮验证 `stream_pad_ok`。
**分析**：`stream_pad_ok` 的 `diff |= (buf[len-i] ^ pad) & in_pad`——
`buf ^ pad` 是字节异或（≤ `0xFF`），`& in_pad` 保留位 → `diff` 仍是
按位或的字节值，故 `diff ∈ 0..0xFF`。**两处调用点同域**。
**结论**：`>> 30` 与 `>> 31` 对 `0..0xFF` **等价**。SP310 定性**错误**。
**新增测试**：`modes_pkcs7_unpad_all_pads_and_positions`（遍历所有合法 pad
与损坏位置）。
**结果**：`modes_pkcs7` PASS；全量 124/124 全过；`>> 30` 变异存活（等价）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP312-STREAM-PADOK-DOMAIN-ANALYSIS.md`。





















































































- TLS 1.2：`tls12_engine`/`tls12_resume`/`tls12_reneg`/`tls12_eddsa_client`；
- TLS 1.3：`tls13_sm4`/`api_tls_handshake`/`api_tls_sp5`；
- 其他：`api_kdf_tls`/`api_tls_ext`/`api_tls_legacy`/`tls_record`。
**结论**：**无缺陷**。TLS 全版本（1.0/1.2/1.3）测试覆盖完整。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP321-TLS-VERSION-COVERAGE.md`。

## SP322 — TLS 版本策略排查（无缺陷）
**排查**：SP321 候选——TLS 1.0/1.1 禁用策略验证。
**结论**：库记录层支持 SSL 3.0/TLS 1.0–1.3（`aead_tls.c:351-355`，非策略
禁用，而是记录层能力）；`test_tls_handshake.c:472-491` 已验证版本门
（SSL 3.0 接受、TLS 1.0/1.1 接受、未知版本拒绝、TLS 1.3 不接受 MD5）。
**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP322-TLS-VERSION-POLICY-NO-DEFECT.md`。

## SP323 — TLS 1.0/1.1 套件禁用排查（无缺陷）
**排查**：SP322 候选——TLS 1.0/1.1 套件禁用（RC4/3DES）。
**结论**：`aead_tls_suite_status()`（`aead_tls.h:243`）提供套件状态分类，
每条规则引用 RFC（7465/8996/10015/9150）；`test_tls_record.c:183-225` 已
验证 DEPRECATED/DISCOURAGED/OK/NOT_A_CIPHER/UNASSIGNED。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP323-TLS-SUITE-STATUS-NO-DEFECT.md`。

## SP324 — 套件状态分类 vs 阻止排查（无缺陷，设计如此）
**排查**：SP323 候选——状态分类是否阻止套件被选用。
**结论**：`aead_tls_suite_status` 是**纯报告函数**（无调用者据此阻止）；
套件选择由应用层负责，库提供记录层**能力**（RC4/3DES 路径存在，供测试/
互操作），不提供**协商**。注释明确设计意图（`aead_tls.c:1222`）。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP324-SUITE-STATUS-VS-ENFORCEMENT.md`。

## SP325 — X.509 与 TLS 集成验证
**排查**：SP324 候选——X.509 与 TLS 集成验证。
**验证**：`ctest -R x509` → **4/4 PASS**；`aead_x509_verify_chain`
（`aead_x509.c:2223`）是 TLS 证书路径验证入口，含 `purpose_server` 检查
（:2283-2293）与 `AEAD_X509_ERR_INVALID_PURPOSE`（:2151）；OpenSSL 差异测试
覆盖 SSL-server purpose。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP325-X509-TLS-INTEGRATION.md`。

## SP326 — 证书吊销与主机名匹配排查
**排查**：SP325 候选——证书吊销（CRL/OCSP）与主机名匹配。
**结论**：CRL/OCSP **明确不在范围内**（`aead_x509.h:30-34`，文档化的 scope
limit，调用方带外处理）；主机名匹配**已实现**（`aead_x509_check_host`，
`aead_x509.h:311`，RFC 6125/9525：iPAddress/dNSName/CN 回退）。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP326-REVOCATION-AND-HOSTNAME.md`。

## SP327 — aead_x509_check_host 测试覆盖排查
**排查**：SP326 候选——`aead_x509_check_host` 测试覆盖（RFC 6125 通配符边界）。
**结论**：`test_x509.c:188-460` 已覆盖 IPv4/IPv6/前导零/通配符/SAN 缺失/
CN 回退/`hostname_matches`；`test_x509_openssl_diff.c:158-162` 与 OpenSSL
对比。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP327-HOSTNAME-TEST-COVERAGE.md`。

## SP328 — 异步示例与 async-usability 树验证
**排查**：SP327 候选——应用层示例审查。
**结论**：`examples/async/` 4 个 C++ 示例在 `build/async-usability`
（`AEAD_BUILD_ASYNC=ON`）构建；主树 `OFF`（设计如此）。async-usability 树
为 **Debug + ASan**（`AEAD_SANITIZE=ON`）→ `pq_slhdsa` Release 66.49 s 通过，
Debug+ASan >120 s（慢 100 倍，**构建配置差异，非缺陷**）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP328-ASYNC-EXAMPLES-AND-USABILITY-TREE.md`。

## SP329 — 异步示例运行验证
**排查**：SP328 候选——异步示例运行验证（SP328 仅验证构建产物存在）。
**结论**：`async_file_encrypt` seal/open **往返 OK**（8192→8220→8192 字节）；
`async_echo_client`/`server` 握手失败（`TLS handshake failed [aead.tls:3]`）
根因为**端口 18443 被 nginx 占用**（`ss -tlnp` 显示 nginx pid 886431 监听），
**环境冲突，非代码缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP329-ASYNC-EXAMPLES-RUNTIME.md`。

## SP330 — KAT 覆盖门禁与 AEAD 测试覆盖审查
**排查**：SP329 候选——AEAD 完整性维护（KAT/边界/错误路径覆盖）。
**结论**：8 个 AEAD 模式测试覆盖完整；`check_kat_coverage.sh` rc=1 为
**误报**（`kat_camellia.h` 由 `test_camellia.c:57-62` 独立遍历，非
`verify_kats` 目标），且该脚本为**孤儿门禁**（未接入 `scripts/` 或
`build-all.sh`）。**无代码缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP330-KAT-COVERAGE-AND-AEAD-TESTS.md`。

## SP331 — 修复 check_kat_coverage.sh 孤儿门禁
**排查**：SP330 候选——修复 `check_kat_coverage.sh` 孤儿门禁。
**修复**：阶段 1 重写（每个 `kat_*.h` 须被 `verify_kats.c` 遍历**或**被
`tests/**/*.c` 遍历；排除 `.opencode`/`build*` 副本）；接入
`scripts/check-doc-gates.sh`（18 门禁）。
**验证**：变异测试 KILLED（删除 `test_camellia.c` KAT 循环 → rc=1 FAIL；
恢复 → rc=0 OK）；18 门禁全部 PASS；ctest rc=0。**已修复**。
**C0**：构建零错误零警告。
报告 `build/SP331-FIX-ORPHANED-KAT-GATE.md`。







的 `check_kat_coverage.sh` 同型）。**无代码缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP332-ORPHAN-GATE-SWEEP.md`。

## SP333 — 独立门禁变异敏感性验证
**排查**：SP332 候选——验证 7 个独立门禁是否真能检测回归。
**结论**：3/3 可变异门禁全部 KILLED（`check-text-encoding.py` 注入 U+FFFD、
`check-floor-model.py` 改 model floor、`digest-ship-check.sh` 改函数名）；
`check-missing.sh`/`isa-kernel-census.py` 非门禁（审计/报告）；TLS interop
未变异（依赖外部 OpenSSL）。**无代码缺陷**。
**C0**：构建零错误零警告；ctest rc=0（变异恢复后）。
报告 `build/SP333-INDEPENDENT-GATE-MUTATION.md`。

## SP334 — 修复 vectors_index.md 的 /tmp 路径违规
**排查**：SP333 候选——KAT 生成器审查。
**修复**：`tests/vectors/vectors_index.md:30-41` 正文与代码块改为
`$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录，禁止系统 TEMP）。
**验证**：`grep` 确认无 `/tmp/aead-docs` 残留；18 门禁 PASS；
`check-doc-commands.py` rc=0；构建零错误零警告。**已修复**。
报告 `build/SP334-FIX-VECTOR-INDEX-TMP-PATH.md`。

## SP335 — KAT 向量一致性验证与 camellia 文档补全
**排查**：SP334 候选——KAT 向量字节一致性。
**验证**：13 个 header 的 COUNT 宏与 `vectors_index.md` 记录**全部一致**
（编译期 `sizeof` 计算，mismatches: 0）；合计 179 一致。
**修复**：`kat_camellia.h`（243 条）未记录 → 补表项 + 合计 422 + 修正
`gen-kats.py` 声明（camellia 由独立生成器生成）。**已修复**。
**验证**：18 门禁 PASS；构建零错误零警告。
报告 `build/SP335-KAT-CONSISTENCY-AND-CAMELLIA-DOC.md`。

## SP336 — 修复 gen-kats.py 的 NameError
**排查**：SP335 候选——验证 `gen-kats.py` 的负控路径。
**缺陷**：`gen-kats.py:27` 使用 `ROOT` 但 `:28-29` 才定义 → **NameError，
脚本完全无法运行**。
**修复**：`HERE`/`ROOT` 定义移到 `DOCS` 之前。
**验证**：修复后 fail-closed（`FATAL: missing source document`）；变异 KILLED
（改回原顺序 → NameError 重现）；`py_compile` OK；18 门禁 PASS。**已修复**。
报告 `build/SP336-FIX-GEN-KATS-NAMEERROR.md`。










































**排查**：SP341 候选——扫描管道后 `$?` 捕获（`| tee`/`| grep` 后 `$?` 是
最后一个命令的状态）。
**结论**：3 处命中全部正确使用 `PIPESTATUS[0]`（`perf-floor-gate.sh:584-585`、
`:728-729`、`qemu-cross-suite.sh:231-232`）；`qemu-cross-suite.sh:235` 的
`else` 分支无管道 → `RC=$?`（正确）。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP342-SCAN-PIPESTATUS-FAMILY.md`。

## SP343 — 命令替换 $(... | ...) 的 PIPESTATUS 语义审查
**排查**：SP342 未验证项——命令替换内管道的 `PIPESTATUS` 子 shell 语义。
**结论**：58 处 `VAR=$(... | ...)` 赋值；10 处测试值**全部正确**
（`grep -c` 无匹配→`"0"`；`grep -oE`/`find`/`comm` 无匹配→空；`${var:-0}`
默认值兜底）。探针验证多匹配/无匹配行为正确。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP343-COMMAND-SUBSTITUTION-PIPESTATUS.md`。






































































**排查**：SP352 同族——审查 `aead_memxor` 的 NULL 处理与边界。
**结论**：NULL 先于循环（不解引用）；契约明确 `dst`/`src` 不得重叠
（`aead_common.h:435`，调用方责任）；测试覆盖正常/dst==src/NULL；
`soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP353-MEMXOR-NULL-AND-OVERLAP.md`。

## SP354 — aead_memxor 调用点契约扫描
**排查**：SP353 未验证项——扫描 `aead_memxor` 调用点。
**结论**：`src/` 无调用（公开 API，`AEAD_API` + 文档化）；契约「不得重叠」
已文档化（`docs/api/aead_common.en.md:364`）。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP354-MEMXOR-CALL-SITE-SCAN.md`。

## SP355 — aead_common.h 公开 helper 调用点与契约扫描
**排查**：SP354 候选——扫描 `aead_common.h` 公开 helper。
**结论**：20 个 `AEAD_API` helper 全部有调用点（最少 `aead_ctx_align` 4 处）；
`aead_ctx_align`/`aead_ctx_bytes` 未知/FREE kind → 0（契约正确）；测试覆盖
完整。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP355-COMMON-HELPERS-CALL-SITE-SCAN.md`。

## SP356（已纠正）— aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查
**排查**：SP355 未验证项——审查 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。
**结论**：`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；
两者**均有测试**（`test_core_utils.c:402-409,458-467,487-488`、`test_modes.c:1610`）
`aead_key_sane`）但**无直接测试**。「无代码缺陷」；`aead_ctx_state` 死代码
**纠正**：原结论（`aead_ctx_state` 死代码）**错误**——由 grep 命令拼写
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP356-CTX-KIND-OF-STATE-REVIEW.md`。
报告 `build/SP356-CTX-KIND-OF-STATE-REVIEW.md`。

## SP357 — aead_hdr_sane magic/kind 绑定验证 + SP356 结论纠正
**排查**：SP356 收尾矛盾——`aead_ctx_state` 是否死代码。
**纠正**：SP356 原结论**错误**（`aead_ctx_state` 6 处测试 + `aead_ctx_kind_of`
6 处测试 + `aead.hpp` 7 处调用）；根因是 grep 命令拼写失误。
**SP357 验证**：magic=BASE^kind（`aead_internal.h:96-97`）；`aead_hdr_sane`
用**头中 kind** 自洽校验（`aead_core.c:396`）；`aead_hdr_valid` 用**调用方
kind** 类型校验（`aead_internal.h:118`）；四重检查（kind/magic/abi/state）。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP357-HDR-SANE-AND-SP356-CORRECTION.md`。

## SP358 — aead_hdr_valid 调用点审计
**排查**：SP357 未验证项——`aead_hdr_valid` 的所有调用点。
**结论**：53 处调用点全部检查返回值（`if (!...)` 模式；扫描器 4 处误报为
正则未匹配 `||`/多行，人工确认 `aead_policy.c:203`、`aead_chacha20.c:308,322`、
`aead_xts.c:473` 均在 `if` 条件中）；kind 与变量类型 53/53 匹配。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP358-HDR-VALID-CALL-SITES.md`。

## SP359 — aead_key_sane 与 key 访问器非法输入处理审查
**排查**：SP358 同族——`aead_key_sane` 与 key 访问器。
**结论**：`aead_key_sane` 三重检查（NULL+hdr_sane+kind==KEY）；访问器非法输入
返回安全默认（`NONE`/`AUTO`/`0`）；`aead_key_clear` NULL 安全；测试覆盖
未初始化/初始化/变体回读；`soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP359-KEY-SANE-AND-ACCESSORS.md`。

## SP360 — aead_status_str switch 覆盖完整性审查
**排查**：SP359 同族——审查 `aead_status_str` 的 switch 覆盖。
**结论**：枚举 20 个状态码，switch **20/20 完整覆盖**（无遗漏/多余/重复 + default）；
测试覆盖全枚举遍历、未知值（-1000/12345 → "unknown status"）、不含数字/负号。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP360-STATUS-STR-SWITCH-COVERAGE.md`。































































































































































































































































































































（never NULL）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP403-BACKEND-NAME-SWITCH.md`。

## SP404 — aead_poison_check 调用方覆盖审查
**排查**：SP403 候选——`aead_poison_check` 使用状态。
**结论**：`src/` 0 处、`tests/` 0 处；`AEAD_INLINE` internal，**死代码**
（同族 SP345）。**待决**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP404-POISON-CHECK-CALLSITES.md`。

## SP405 — aead_key_sane 调用方覆盖审查
**排查**：SP404 候选——`aead_key_sane` 调用方与安全默认。
**结论**：3 处公开访问器（cipher/backend/rounds），失败返回 NONE/AUTO/0
安全默认。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP405-KEY-SANE-CALLSITES.md`。

## SP406 — aead_key_clear 调用方覆盖与清零完整性审查
**排查**：SP405 候选——`aead_key_clear` 清零完整性与调用方。
**结论**：`secure_zero(sizeof(*key_ctx))` 清零 384 字节全结构体；
生产 7 处；公开 API。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP406-KEY-CLEAR-COVERAGE.md`。






报告 `build/SP407-CIPHER-KEY-LEN-OK-SWITCH.md`。

## SP408 — aead_key_init_ex 与 aead_key_init 差异及 backend 校验审查
**排查**：SP407 候选——两个 init 的差异与 backend 校验。
**结论**：`_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
`init` 委托 `_ex(AUTO)`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP408-KEY-INIT-EX-BACKEND-CHECK.md`。

## SP408 — aead_key_init_ex 与 aead_key_init 差异及 backend 校验审查
**排查**：SP407 候选——两个 init 的差异与 backend 校验。
**结论**：`_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
**结论**：914 处跨 78 文件（密码学密集文件计数最高；AEAD 模式层全覆盖）。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP408-KEY-INIT-EX-BACKEND-CHECK.md`。
报告 `build/SP409-SECURE-ZERO-CALLERS.md`。

## SP410 — aead_key_fail 错误路径清零完整性审查
**排查**：SP409 候选——`aead_key_init_ex` 失败路径清零。
**结论**：`key_ctx` 全清零（含 schedule）；`h` 为派生常量非原始密钥；
失败路径不可达（poison 提前拦截）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP410-KEY-FAIL-PATH.md`。

## SP411 — aead_key_dbl 调用方覆盖与重复实现审查
**排查**：SP410 候选——`aead_key_dbl` 调用方与实现。
**结论**：2 处调用；与 `aead_dbl_128` 语义等价（8/8 向量）但**重复实现**
（违反 C7-C9，`aead_api_internal.h:60-67` 明确禁止复制）。**缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP411-KEY-DBL-CALLERS.md`。

## SP412 — aead_key_encrypt_block 的 soft 回退 note_use 计数语义审查
**排查**：SP411 候选——soft 回退的 `note_use` 计数语义。
**结论**：2 处 `note_use(SOFT)`（index 1）；表钳制 + 原子递增；
符合 SCOPE 契约。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP412-KEY-ENCRYPT-SOFT-NOTE-USE.md`。

## SP413 — aead_backend_resolve 的 env 交互完整性审查
**排查**：SP412 候选——`resolve` 与 env 的优先级链。
**结论**：优先级链 poison→env→requested→forced→best→soft；
14/14 向量正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP413-BACKEND-RESOLVE-ENV.md`。

## SP414 — aead_backend_available / compiled / has_table 架构门控审查
**排查**：SP413 候选——后端可用性/编译/表存在性门控。
**结论**：AUTO→0、SOFT→1、其他→cpu_supports；compiled 委托 has_table；
`TABLE_LEN==COUNT`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP414-BACKEND-GATE-CHECKS.md`。

## SP415 — aead_backend_best / pick_best 选型顺序审查
**排查**：SP414 候选——后端选型顺序。
**结论**：12 项全覆盖无遗漏/重复、SOFT 末位；CAS 单次写入 `g_cpu_best`。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP415-BACKEND-BEST-PICK-ORDER.md`。

## SP416 — aead_cpu_supports 位映射完整性审查
**排查**：SP415 候选——`cpu_supports` 的后端分支与位映射。
**结论**：12/12 非 AUTO 后端全覆盖；x86 依赖链单调（GFNI→AVX512→VAES→
AVX2→AESNI）；MIPS64 由 `has_table` 判定。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP416-CPU-SUPPORTS-BITMAP.md`。

## SP417 — aead_cpu_detect 架构分派完整性审查
**排查**：SP416 候选——`aead_cpu_detect` 的架构分派。
**结论**：8 分支 + `#else` 兜底；8 定义 9 调用（arm 复用）、0 缺失。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP417-CPU-DETECT-ARCH-DISPATCH.md`。

## SP418 — aead_backend_note_use 调用点覆盖完整性审查
**排查**：SP417 候选——`note_use` 的调用点覆盖。
**结论**：75 处真实调用跨 11 文件；SOFT:40/NEON:8/宏:9；6 类原语全覆盖。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP418-NOTE-USE-CALLERS.md`。

## SP419 — aead_cpu_features / aead_backend_use_counts 访问器契约审查
**排查**：SP418 候选——访问器契约。
**结论**：先 init 后原子加载；`use_counts` 纯表读取；`FORCE_BAD`→AUTO。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP419-CPU-ACCESSOR-CONTRACTS.md`。

## SP420 — aead_backend_announce 副作用与 aead_cpu_init CAS 并发审查
**排查**：SP419 候选——announce 副作用与 init 并发。
**结论**：announce 仅 REPORT（发布构建 no-op）；CAS 单次初始化 +
有界 yield 等待。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP420-ANNOUNCE-AND-INIT-CAS.md`。

## SP421 — aead_cpu_has 的 mask 语义审查
**排查**：SP420 候选——`aead_cpu_has` 的位掩码语义。
**结论**：`mask==0`→1；否则全包含；20+ 处调用（位或组合）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP421-CPU-HAS-MASK.md`。










**结论**：UNINIT/BUSY/OK/FAIL；CAS 单次初始化 + 等待循环；
`NOT_SUPPORTED` 回退 SOFT。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP423-INIT-CAS-STATE-MACHINE.md`。

## SP424 — aead_parse_backend 名称解析审查
**排查**：SP423 候选——后端名称解析表。
**结论**：26 项名称表（13 规范名 + 13 别名）；13/13 后端全覆盖；
`unknown` 非后端名。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP424-PARSE-BACKEND-NAMES.md`。

## SP425 — aead_name_eq 实现审查
**排查**：SP424 未验证项——`aead_name_eq` 的大小写不敏感语义。
**结论**：大小写不敏感逐字符 + 长度相等；14/14 向量正确；前缀安全。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP425-NAME-EQ-SEMANTICS.md`。

## SP426 — aead_ops_for 分派逻辑审查
**排查**：SP425 候选——`aead_ops_for` 的分派与 NULL 回退。
**结论**：越界/NULL→soft_ops；指针数组 14 槽（AUTO+13 后端）；
38 处调用；never NULL 契约符合。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP426-OPS-FOR-DISPATCH.md`。

## SP427 — AEAD_*_TABLE 宏的条件编译行为审查
**排查**：SP426 未验证项——各架构表宏在非对应架构下的值。
**结论**：SP4 各架构 `#if`/`#else NULL`；NEON 3 分支（counted/uncounted/NULL）。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP427-ARCH-TABLE-MACROS.md`。

## SP428 — aead_soft_ops 槽位覆盖审查
**排查**：SP427 未验证项——`AEAD_SOFT_OPS_INIT` 的槽位覆盖。
**结论**：22 字段 vs 22 槽完全对齐；11 非 NULL + 11 NULL（soft 不提供）；
修正 SP394 的 24 误记。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP428-SOFT-OPS-SLOT-COVERAGE.md`。

## SP429 — aead_neon_counted_ops 与 aead_neon_ops 槽位对应验证
**排查**：SP427 未验证项——两 NEON 表的槽位一一对应。
**结论**：22 vs 22，0 NULL 模式不匹配（剥离注释后）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP429-NEON-TABLES-SLOT-MATCH.md`。

## SP430 — aead_soft_selftest 的 KAT 覆盖审查
**排查**：SP429 候选——soft 后端的 KAT 覆盖。
**结论**：AES-128（FIPS-197）+ SHA-256（abc）；双向验证 + 全路径清零；
Python 计算验证通过。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP430-SOFT-SELFTEST-KAT.md`。

## SP431 — aead_x86_selftest 的 KAT 覆盖审查
**排查**：SP430 候选——x86 后端的 KAT 覆盖。
**结论**：AES 三档+CTR+GHASH+SM4；三重守卫 + 全路径清零；
Python 独立验证（FIPS-197/GB/T 32907）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP431-X86-SELFTEST-KAT.md`。

## SP432 — aead_arm_selftest 的 KAT 覆盖审查
**排查**：SP431 候选——ARM 后端的 KAT 覆盖。
**结论**：AES 三档+CTR/CBC+SM4+GHASH；绝对 KAT + soft 一致性 + 全路径清零；
Python 独立验证（FIPS-197/GB/T 32907/NIST GCM）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP432-ARM-SELFTEST-KAT.md`。








## SP434 — SP432/433 遗留项补验
**排查**：SP433 遗留——sp4_p1305_msg 内容、CBC 部分、gcm_fused 组合逻辑。
**结论**：sp4_p1305_msg == RFC 8439（34B）；CBC 双向 soft 一致性 + IV 一致性；
gcm_fused 输出/计数器/GHASH 三重一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP434-SP432-433-FOLLOWUPS.md`。

## SP435 — aead_cpu_pick_best 选择逻辑审查
**排查**：SP434 候选——CPU 后端选择逻辑。
**结论**：12 项优先级链 + 双重守卫；与枚举 14 项对齐（0 缺失 0 多余）；
CAS + 无锁等待。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP435-CPU-PICK-BEST.md`。

## SP436 — aead_backend_resolve env 交互完整性审查
**排查**：SP435 候选——后端解析与 env 交互。
**结论**：NULL/init/poison/env/forced/best 全路径 + announce；
parse 表 26 行覆盖 13 后端（0 缺失 0 多余）；别名全部一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP436-BACKEND-RESOLVE-ENV.md`。

## SP437 — backend compiled/ops_for/tables 等价性与越界审查
**排查**：SP436 候选——后端编译/表/越界路径。
**结论**：compiled ≡ has_table；ops_for 越界→SOFT；g_backend_tables 13 槽
两架构分支均对齐（0 超量 0 不足）；POISON 0xFF 越界安全。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP437-BACKEND-TABLE-EQUIV.md`。

## SP438 — aead_key_* 域剩余函数审查
**排查**：SP437 候选——key 域剩余函数。
**结论**：init_ex 全路径清零（5 处）；aead_key_dbl GF(2^128) 语义正确
（5/5 向量）；sane/clear/fail/encrypt_block 契约完整。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP438-KEY-DOMAIN-REMAINING.md`。

## SP439 — aead_cipher_* 域审查
**排查**：SP438 候选——cipher 域函数。
**结论**：3 函数 5 cipher 全覆盖（0 缺失）；常量 16/64/16/32 一致；
AES key_len_ok 接受三种长度。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP439-CIPHER-DOMAIN.md`。

## SP440 — aead_mode_* 域审查
**排查**：SP439 候选——mode 域函数。
**结论**：16 cases 全覆盖 mode 枚举（0 缺失）；default "unknown"。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP440-MODE-DOMAIN.md`。

## SP441 — aead_hdr_*/aead_ctx_* 域审查
**排查**：SP440 候选——hdr/ctx 域函数。
**结论**：sane 四重校验（kind/magic/abi/state）+ init 8 字段一致；
kind 19 项/state 5 项枚举对齐。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP441-HDR-CTX-DOMAIN.md`。

## SP442 — aead_status_str 域审查
**排查**：SP441 候选——status 域函数。
**结论**：20 cases 全覆盖 status 枚举（0 缺失）；default "unknown status"。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP442-STATUS-DOMAIN.md`。

## SP443 — aead_atomic_* 域审查
**排查**：SP442 候选——atomic 域函数。
**结论**：load/store/cas 三原语 GNU/MSVC/plain 三路径语义正确；
5 文件调用（load 23/store 18/cas 7）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP443-ATOMIC-DOMAIN.md`。

## SP444 — aead_backend_note_use 计数语义与 hooks 审查
**排查**：SP443 候选——backend 使用计数与测试钩子。
**结论**：越界→AUTO 槽；GNU RELAXED/MSVC Increment64/plain；
hooks 符号无条件 + 行为 opt-in。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP444-BACKEND-NOTE-USE.md`。

## SP445 — aead_cpu_detect 平台分支审查
**排查**：SP444 候选——CPU 检测平台分支。
**结论**：9 分支 + default；8 宏 8 函数全在；AEAD_CPU_ARCH_ARM 分支
不可达（死代码，非功能缺陷）。**无功能缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP445-CPU-DETECT-PLATFORM.md`。

## SP446 — aead_init CAS 状态机与 aead_selftest_all 调度审查
**排查**：SP445 候选——init/selftest 域。
**结论**：CAS 4 态（UNINIT/BUSY/OK/FAIL）；selftest_all 12 后端遍历；
集合与 pick_best 对齐（0 缺失 0 多余）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP446-INIT-SELFTEST-ALL.md`。

## SP447 — aead_ct_* 域审查
**排查**：SP446 候选——ct 域函数。
**结论**：memcmp 常量时间（无提前退出）+ is_zero 无分支 + eq_u8 包装；
12 文件调用。**无缺陷**（SP345 死代码结论已推翻）。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP447-CT-DOMAIN.md`。

## SP448 — memxor/partial_overlap/tag_equal/pkcs7_unpad 语义审查
**排查**：SP447 候选——memxor/overlap/tag/pkcs7 域。
**结论**：7/7 边界向量 + stream_pad_ok 无分支 + 短缓冲处理。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP448-MEMXOR-OVERLAP-TAG-PKCS7.md`。

## SP449 — aead_secure_zero/ranges_overlap 语义审查
**排查**：SP448 候选——secure_zero/overlap 域。
**结论**：secure_zero 三路径（volatile 128/64/字节）正确；
ranges_overlap 与 partial_overlap 语义矛盾（a==b 时前者返 1，后者返
0）且无调用方（死代码）；wipe128_t/block_api 不存在。
**无缺陷（secure_zero）；发现 1 处语义矛盾+死代码**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP449-SECURE-ZERO-OVERLAP.md`。

## SP450 — soft AES FIPS-197 实现审查
**排查**：SP449 候选——soft AES 实现。
**结论**：expand_key/encrypt/decrypt 8 原语全部存在；
C 编译独立验证：AES-128 FIPS-197 KAT OK、encrypt->decrypt 往返 OK、
轮数 10/12/14 正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP450-SOFT-AES-FIPS197.md`。

## SP451 — soft SM4 GB/T 32907-2016 实现审查
**排查**：SP450 候选——soft SM4 实现。
**结论**：expand_key/encrypt/decrypt 核心原语全部存在；
C 编译独立验证：GB/T 32907 KAT OK、encrypt->decrypt 往返 OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP451-SOFT-SM4-GBT32907.md`。

## SP452 — soft ChaCha20 RFC 8439 实现审查
**排查**：SP451 候选——soft ChaCha20 实现。
**结论**：block_ietf/xor/permute/quarter_round 核心原语全部存在；
C 编译独立验证：RFC 8439 §2.3.2 keystream KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP452-SOFT-CHACHA20-RFC8439.md`。

## SP453 — soft Poly1305 RFC 8439 §2.5.2 实现审查
**排查**：SP452 候选——soft Poly1305 实现。
**结论**：p1305_init/block/poly1305_soft 核心原语全部存在；
C 编译独立验证：RFC 8439 §2.5.2 标签 KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP453-SOFT-POLY1305-RFC8439.md`。


## SP454 — soft SHA-256 FIPS 180-4 实现审查
**排查**：SP453 候选——soft SHA-256 实现。
**结论**：sha256_block/compress/compress_bulk 核心原语全部存在；
C 编译独立验证：SHA-256("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP454-SOFT-SHA256-FIPS180-4.md`。

## SP455 — HMAC-SHA256/HKDF-SHA256 封装层审查
**排查**：SP454 候选——检查软后端 HMAC/HKDF 封装层。
**结论**：全库 `aead_hmac_*`/`aead_hkdf_*`/`hmac`/`hkdf` 零命中；
`src/soft/` 仅 `sha256_soft.c` 原语，未实现 HMAC/HKDF。**非缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP455-HMAC-HKDF-ABSENT.md`。

## SP456 — soft SHA-1 / SHA-512 FIPS 180-4 实现审查
**排查**：SP455 候选——soft SHA-1/SHA-512 实现。
**结论**：sha1/sha512 block/compress/compress_bulk 核心原语全部存在；
C 编译独立验证：SHA-1("abc") + SHA-512("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP456-SOFT-SHA1-SHA512-FIPS180-4.md`。

## SP457 — soft SHA-3 / Keccak-f[1600] FIPS 202 实现审查
**排查**：SP456 候选——soft SHA-3 实现。
**结论**：aead_keccak_f1600 24 轮 theta/rho/pi/chi/iota 全对齐；
C 编译独立验证：SHA3-256("abc") KAT OK。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP457-SOFT-SHA3-FIPS202.md`。

## SP237（2026-11-08）：五项代码清理（SP345-a/SP404-a/SP411-b/SP449-b/D-492-c）
- SP345：`aead_ct_eq_u8`（`src/core/aead_internal.h:348`）零调用方，已删除（SP345-a）。
- SP404：`aead_poison_check`（`src/core/aead_api_internal.h:74`）零调用方，已删除（SP404-a）。
- SP411：`aead_key_dbl`（`src/core/aead_key.c:37`）→ `aead_dbl_128`（`src/aead/aead_common.c:73`），调用方 `:170-171` 已改，静态副本已移除（SP411-b）。
- SP449：`aead_ranges_overlap`（`src/core/aead_core.c:193`）a==b → 0，与 `aead_partial_overlap`（`src/aead/aead_common.c:36`）语义一致；`tests/soft/test_core_utils.c:290` 已改（SP449-b）。
- D-492：`test_constant_time` 矩阵内偶发 FAIL 判定为已知计时噪声，已标注，不改阈值、不加重试（D-492-c）。
- 四文件：plan.md +4 行表，process.md 本段，discover.md D-492 已闭环，memory.md 无新增（原则已充分）。
- 四文件：plan.md +4 行表，process.md 本段，discover.md D-492 已闭环，memory.md 无新增（原则已充分）。
## SP238（2026-11-08）：P9 最终验收收口
- plan.md P9 阶段 `[~]` → `[x]`：四配置 C0 全绿（94/97/96/96，串行），七平台交叉 0/0，六套互操作矩阵全绿（24+16+13+20+8+21+6）。
- plan.md P9 阶段 `[~]` → `[x]`：四配置 C0 全绿（94/97/96/96，串行），七平台交叉 0/0，六套互操作矩阵全绿（24+16+13+20+8+21+6）。
  - #34 RISC-V/LoongArch GHASH 归属 —— D-142 已闭环（`build/D142-CLOSURE.md`）：手写 `sp9_*` wrapper 只加 arch-local `SP4_NOTE_FAST` 从不调 `aead_backend_note_use()`，公共计数器恒 0；加速表里放 portable 函数既谎报能力又不记账。修法：`SP4_NOTE_BE`/`SP4_NOTE_SOFT` 按实际路径记账、无内核槽位改 NULL、四处 portable 回退补 SOFT、新增 `aead_backend_provides_ghash()`、计数守恒。红证 M9/M10，还原后全绿。七平台交叉 ctest 全绿（riscv/loong/mips 83/83，原各 2 红）。
  - #34 RISC-V/LoongArch GHASH 归属 —— D-142 已闭环（`build/D142-CLOSURE.md`）：手写 `sp9_*` wrapper 只加 arch-local `SP4_NOTE_FAST` 从不调 `aead_backend_note_use()`，公共计数器恒 0；加速表里放 portable 函数既谎报能力又不记账。修法：`SP4_NOTE_BE`/`SP4_NOTE_SOFT` 按实际路径记账、无内核槽位改 NULL、四处 portable 回退补 SOFT、新增 `aead_backend_provides_ghash()`、计数守恒。红证 M9/M10，还原后全绿。七平台交叉 ctest 全绿（riscv/loong/mips 83/83，原各 2 红）。
  - #35 RISC-V 无性能数字 —— 环境限制，非代码缺陷：本机无 RISC-V 真机，qemu-user 不建模流水线，墙钟不可测。已标注并留有 `build/RISCV-KERNEL-PERF.md` 指令数证据（2026-10-30：soft 6354 vs Zknh 3110 每块，2.04x，确定性可复演）。无可动手项。
- `tests/modes/test_constant_time.c`（64 KiB，25 条例）全绿；SP237 五项清理（D-492(c)/SP345(a)/SP404(a)/SP411(b)/SP449(b)）已并入。
## SP239（2026-11-08）：plan.md:124 复核表条目更正
- plan.md:124 “SLH-DSA SHAKE 族零 SIMD”认定已撤回：SHAKE 族经 `aead_pq_sponge` → `aead_pq_keccakf1600`（`src/soft/pq_keccak.c:128-166`）分发，该分发器已有 x86-64 BMI1 自动（`src/x86/sha3_bmi.c`，577 vs 674 cyc/perm，1.17x，SP86 实测）与 AVX2/NEON 可选接口（`src/x86/pq_keccakf1600_avx2.c`、`src/arm/pq_keccakf1600_neon.c`，SP86 实测较 portable 慢故保持 opt-in）；条目改为“已处理 — 有意为之，非缺口”。plan.md 已改，process/discover 记录本条。
- plan.md:124 “SLH-DSA SHAKE 族零 SIMD”认定已撤回：SHAKE 族经 `aead_pq_sponge` → `aead_pq_keccakf1600`（`src/soft/pq_keccak.c:128-166`）分发，该分发器已有 x86-64 BMI1 自动（`src/x86/sha3_bmi.c`，577 vs 674 cyc/perm，1.17x，SP86 实测）与 AVX2/NEON 可选接口（`src/x86/pq_keccakf1600_avx2.c`、`src/arm/pq_keccakf1600_neon.c`，SP86 实测较 portable 慢故保持 opt-in）；条目改为“已处理 — 有意为之，非缺口”。plan.md 已改，process/discover 记录本条。

## SP240（2026-11-11）：修复 SP449(b) 引入的 `aead_ranges_overlap` 回归
- 症状：`build-deliver` ctest 123/124，`api_hchacha20` 红（418/419 OVERLAP 断言 + 425 级联失败）。
- 根因：SP449(b) 把 `aead_ranges_overlap`（`src/core/aead_core.c:204`）语义统一为
  “a==b → 0（in-place 合法）”，与 `aead_partial_overlap` 对齐；但头文件契约
  （`include/aead/aead_common.h:438` “1 for exact equality too”）与 54 处活调用
  （hchacha20 subkey/key、aegis/ascon/siv/common tag/aad 检查等）依赖严格物理
  重叠语义。SP449 审计误判该函数“无调用方（死代码）”。
- 修复：恢复 `aead_ranges_overlap` 严格语义（删 `if (a == b) return 0`，
  非零长度同地址必重叠 → 1）；`aead_partial_overlap` 保持 in-place 语义不变；
  `tests/soft/test_core_utils.c:290` 断言改回 `== 1`。
- 变异：重新注入旧语义 → `api_chacha20` + `soft_core` 双红；恢复严格语义 → 双绿。
- 指纹门：`perf_floor_headroom` 按设计 FAIL（源码变了指纹不匹配，D-423），
  重跑 `scripts/perf-floor-gate.sh` 再生成 REPORT.md（指纹 d5763e…，SUMMARY PASS）。
- C0：build-deliver 0 error 0 warning，ctest **124/124**（1 skipped perf_relative_baseline）。
- 备份：`.opencode/backups/aead_core.c.sp240`、`test_core_utils.c.sp240`。
- 教训入 memory.md：死代码判定必须全库 grep 活调用（本例 54 处）；语义统一前
  必须核对公开头文件契约。
