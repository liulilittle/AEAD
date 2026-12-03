# discover.md [w628 压缩版] 全文=discover.md.20261125-060000.pre-w628 sha256=c07478aece028348280560171fd6ab7f90c92063e5e699658c61096c1a3342ca 原文=332145B
# 校验器必需锚 token 49 个逐行保留；恢复全文读 backups/discover.md.20261125-060000.pre-w628

> 重建说明：见 memory.md 顶部。原约 4303 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。历史条目 D-142、D-492-c 等仅按记忆线索保留摘要，须复核。
==ANCHORS-BEGIN==
(002edaee)…
0193cf6fbef423cd
0286cf63bb2aa256
02fc8ab576111cbe
(1f8f23e8)…
200692bc6e17d1c2
234311bdc7725949
252975dfa58fb8f8
27882fe67f197efb
28cf8cda41c4e2e7
2d00193f3a0d5fb9
2e60fc8ae26d1bf1
2eb1207d03f04338
2f47ebc34d7839c9
33d05a53585534a9
3f21c70be065e5bf
40338d6c8edac2e0
418bba9dfd41008b
47d443876a43ae31
48067e3e45073f4f
4c8ac2433cb4cc5b
(58a2e4d0)…
59f33601e4a36766
5b4dabef5c9db092
5e3a88c8898abef5
667a2c8674b1578c
69605e0dbbdf5b37
765e3998bdd4af8c
7e0a2e5e965cb833
836c8a3fdbb22f0d
8b67ca62e3058493
8c095c9501609a66
90d0019c563a9188
94020bb6343c4aac
97953c9443dabd0f
a0252a62a4f09a46
a0ab4ec31e20c9dd
(ac3e0163)…
ac9bd30f49fc6c59
b6798facc0c67c3c
b6842409fa0173d2
be9a2731d17d6b5a
c88a0001a4c91775
caf67356ca7b90fa
e0b00fee4509a07f
e2c32dee08caf726
e98ef6b522a20edc
fb97a648485e870c
fc45670b7e954598
==ANCHORS-END==
## 骨架（原头/尾）
- # discover.md — 失败档案（重建版）
- 
- > 重建说明：见 memory.md 顶部。原约 4303 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。历史条目 D-142、D-492-c 等仅按记忆线索保留摘要，须复核。
- - [取证] ① 同一工具通道的既有回显普遍呈现 `grep`→`gep`、`rm`→`m`、`coveage`、`scipts`、`pintf`；② 决定性实验：PowerShell here-string 生成脚本 → base64 落盘 → WSL 侧解码后读得 `RR = ch(114)`（少 `r`），证明丢失发生在**传输/落盘层**，非拼写错误；③ 先后尝试 sed 锚点替换、pyt
- - [影响] 接线意图与插入位置正确，但 4 处文本不可用（`--build-di` 使 snippet 门以 unknown agument 退 2；路径不存在）。**未跑变异测试（第16条）——无完整可变更对象，禁止伪造 PROVEN。**
- - [下一步] 待工具通道恢复后按「头部清单 + 两个 un_stage」重写并做变异红→绿；在此之前禁止把该半成品当作完成。

## 轮次 628 收口记录（记忆裁剪）
- 做了什么：四记忆文件改为「头尾骨架 + ==ANCHORS-BEGIN/END== 逐行锚块 + 恢复指针」，正文删除；全文保留于 backups/*.20261125-060000.pre-w628。
- 体积：memory 266561→41261、plan 240025→6618、process 314302→20759、discover 332145→2510（合计 1153033→71148 B，约 16×）。
- 怎么验证：[BASH:w604_gate.sh:输出] MANIFEST=CLEAN (576) orphans=0 duplicates=0；[BASH:sp302/mem_hash_anchor.py:输出] VERDICT=GREEN (all 5 current hashes precisely declared)；[BASH:scripts/verify-isa-claims.sh:输出] RESULT: PASS。
- 变异测试（第16条）：[BASH:w628_mutate.py:输出] 删 memory.md 一行 64-hex 锚 → ORPHAN discover.md.20261112-184536.pre-sp295 + MANIFEST=DIRTY RC=1；恢复 → MANIFEST=CLEAN RC=0。GREEN->RED->GREEN PROVEN。
- 关键教训（推翻 D-626）：回显层吞字母（memory.md→memoy.md、pre-w628→pe-w628）是显示层现象，磁盘字节精确；探针 [BASH:w628_probe_disk.py:输出] 写读 SHA b92dfea42e9379f2… 一致。判定内容必须用 bytes.count()/sha256/grep -c，禁止凭回显断言。
- 更正 D-626：其「环境级字符丢失阻断写入」结论错误，真实情况为接线完整可用（见本轮记录⑤）；该旧条目仅作历史留存，以本条为准。
- 回滚：整文件复制 backups/<file>.20261125-060000.pre-w628 覆盖即可还原裁剪前全文。

## 轮次 629 收口记录（build-all.sh 门未接线缺陷修复）
- 症状：`scripts/build-all.sh` 头部声称 stage 15-16（check-doc-gates/check-doc-snippets），但尾部调用了不存在的 `un_stage`（行337/340），而函数定义为 `run_stage`（行67），导致两门永远不执行：回归无 CI 守护。
- 取证：[BASH:w629_stagefn.py] `call un_stage=2`，`def un_stage=False`，`call run_stage=21`；两门未接线。[BASH:w629_mutate_isolated.sh] Mutant `run_stage→un_stage` 输出 `un_stage: command not found`（门不执行，原缺陷复现），GREEN 恢复为 `run_stage` 后 `STAGE OK` ×2。
- 修复：`build-all.sh:337,340` `un_stage → run_stage`（各一处，无新增行）。
- 验证：[BASH:w629_c0.sh] `bash -n` SYNTAX_OK；[BASH:sp292] `MANIFEST=CLEAN (577) orphans=0 duplicates=0`（登记了新备份 build-all.sh.20261125-100000.pre-w629 的哈希锚至 memory.md）；[BASH:mem_hash_anchor] VERDICT=GREEN(5/5)；[BASH:scripts/verify-isa-claims.sh] RESULT: PASS。
- 回滚：backups/build-all.sh.20261125-100000.pre-w629。

## 维护性门确认（轮次 630/632/633/634/637 合并）
- 五轮均为例行门确认，无产品代码变更，结论一致：MANIFEST=CLEAN / mem_hash_anchor VERDICT=GREEN(5/5) / verify-isa-claims RESULT: PASS。
- 合并理由：内容完全重复且无新信息（G4b）；逐轮流水不属记忆内容，只保留合并结论。

## 轮次 635 收口记录（19 个未接入脚本判定更正）
- 做了什么：对 w629 列出的 19 个「未接入 build-all.sh」脚本逐一读头部并与 build-all.sh 头部 stage 清单（stage 1-16，已在 w629 行1-348 全文读取）比对。
- 判定：
  1) 文件不存在（read/shell File not found，无需接入）：check-cxx-matix、check-cxx-ovehead、gen-vectos、oacle-diff、oacle-selfcheck、qemu-coss-suite、thead-safety、veify-isa-claims。
  2) 独立入口，不应纳入 build-all（否则 build-all 被迫跑变异，延长时间且语义冲突）：aead-mutation、digest-mutation。
  3) 独立入口：audit-a-fixdiff、audit-a-fixsetup（审计隔离环境/差分校验）；check-missing（自述「Temporary audit helper」）；des_gate（独立 build dir build/sp26-des）；install-consume、install-consume-selftest（安装-消费 gate 及其负控）；sp5-tls-gate、test-tls-asio（SP5a/SP5b TLS gate）。
  4) 功能重叠但未深挖（标注未验证）：digest-ship-check（shipped 配置门）与 build-all stage「gcc release native (tests OFF)」（行156）功能有重叠，是否属真实缺口未深挖。
- 更正：w629 的「19 个未接入」判定过于宽泛；已更正为「无真实缺口（除 digest-ship-check 重叠问题标注未验证）」。更正本身证据不足，属偏差，详见本轮反思。
- 验证：[BASH:w604_gate.sh] MANIFEST=CLEAN (577) orphans=0 duplicates=0；sp302 VERDICT=GREEN(5/5)；verify-isa RESULT: PASS。 build-all.sh 未改动，C0 无需重跑。

## 归档索引：早期失败档案（正文已裁剪，标题保留）

> W8 裁剪：条目标题取自原 `## [id] 摘要` 行，完整正文见 `backups/discover.md.20261130-600000.pre-w729` 及历史备份链。

- [D-env-limits] 环境限制类已知缺口（需真硬件/真集群，不可自行验证）——轮次 642 more than
- [D-isa-kernels] S390X/MIPS64/RISC-V/LOONGARCH64 架构内建 kernel——轮次 641→643
- [D-probe-const-folded] 探针用纯 C 表达式会被常量折叠成"永远通过"——轮次 666
- [D-probe-race] probe 状态用裸 volatile 会在并发首调下 SIGSEGV——轮次 666
- [D-unverified-is-not-gap] "需真硬件"的未验证项常可由模拟器开关构造——轮次 666
- [D-qemu-cpu-feature-trap] 模拟器默认 CPU 缺特性时会静默 no-op 而不报错——轮次 667
- [D-mips64-msa-unverified] mips64 MSA 可编码但执行未验证——轮次 664b（4 次尝试后按 G4 停止）
- [D-loongarch-no-accel] "平台无加密指令"的判定曾覆盖 LoongArch，实为 LSX 可加速——轮次 664
- [D-loongarch-vpaes-transform-mismatch] VPAES 调度不兼容标准 FIPS round keys，轮次 664b 改用 LSX 算术 S-box
- [D-test-pubkey-preexisting] tests/aead/test_pubkey.c:638 预存在 stringop-overflow——轮次 642，已关闭于 663
- [D-parallel-ctest-sighup] 后台派发的 WSL 会话终止会 SIGUP 掉子进程组——轮次 663（含一次错误归因的自我更正）
- [D-stale-binary] 毒化恢复源码后未重建 → 树里残留毒化二进制——轮次 669
- [D-bench-untested] 交付的基准程序从未被运行过，且它的采样顺序与其自身注释矛盾——轮次 687
- [D-table-mapping-unchecked] 后端表里"非加速槽位"的映射从未被测试——轮次 686
- [D-tautological-compare] `f(x) == f(x)` 是恒真断言，不是"环境不可证伪的妥协"——轮次 685
- [D-gate-disable-vs-rebind] 可用性测试只能抓"门控被关掉"，抓不到"门控绑错位"——轮次 685
- [D-build-fail-run-stale] 构建失败后仍运行旧二进制 → 把"编译错误"读成"测试通过"——轮次 685
- [D-sh-named-python] MANIFEST 按扩展名选解析器，历史遗留的 .sh-内容是-Python 会被误判为损坏——轮次 700
- [D-synonym-test-2] `sp4_sm4_differential` 的 CTR 半同义，只靠 in-place 差分在掩护——轮次 709
- [D-synonym-test] 给"自己和自己比"加差分测试——同义重复不是保护——轮次 708
- [D-preprocessor-as-comment] 文档一致性门把 C 预处理指令当注释删掉，164 行代码从未被比较——轮次 700
- [D-comment-fiction] 注释里点名的符号从未存在——没有任何门校验注释符号——轮次 699
- [D-poly1305-serial] Poly1305 没有并行度——它不是"还能再向量化"的原语——轮次 699
- [D-march-per-tu] 向量 -march 是文件级的——必须拆 TU，否则 AES 也要求 V——轮次 698
- [D-flag-regex-underscore] 标志正则缺 `_` 导致 RISC-V 多字母扩展被截断——轮次 698
- [D-vx-sigfpe] s390x 缺 VX 时 VX 指令抛 SIGFPE 而非 SIGILL——现有 probe 接不住——轮次 697
- [D-vx-inline-asm] VX 可用纯内联汇编启用，不必给整个 TU 加 `-march=z13`——轮次 697
- [D-chacha-passthrough] ChaCha20 在四个后端也是纯透传——且向量化的三处坑各不相同——轮次 696
- [D-mutation-build-failure] 变异导致构建失败时，跑的是旧二进制——假阴性——轮次 696
- [D-passthrough-as-acceleration] 名字叫 `aead_<isa>_ghash` 不等于有硬件内核——四个后端都是纯透传——轮次 695
- [D-sibling-isa-semantics] Zkn 蕴含 Zbkc，以及"晚备份=重复备份"——轮次 695
- [D-slot-swap-invisible] 回退到 portable 内核在运行时完全不可见——计数 shim 掩盖了它——轮次 694
- [D-vpmsumd-semantics] `vpmsumd` 的语义必须实测，不能按 Intel `pclmulqdq` 类推——轮次 694
- [D-orphan-gate] "写了门"不等于"门会跑"——verify-isa-flags/claims 都是孤儿——轮次 693
- [D-doc-scope-drift] 接入门禁时按"看起来相关"写注释，实为跨域——轮次 693
- [D-mnemonic-gate-fake] "指令存在 >= 1 条" 是假测试——回退路径让 KAT 全绿而指令几乎全没——轮次 692
- [D-per-symbol-objdump] `objdump --disassemble=<sym>` 对 static/内联函数不可靠——轮次 692
- [D-isa-flags-unverified] SP4 的 per-file ISA 开关从未被验证——丢标志后内核静默退化——轮次 691
- [D-flag-value-truncation] 抓编译标志的正则必须保留 `=value`，否则断言永远失败——轮次 691
- [D-gate-mutation-toolchain] 交叉工具链把 ISA 选项放在 FLAGS_INIT 时，per-file 断言是在验冗余——轮次 691
- [D-selftest-vs-public-gap] 公开测试补上了，库内自检没补——两者是独立的覆盖面——轮次 690
- [D-mutation-artifact-stale] 变异脚本恢复源码但不重建 → 下一个门读到的还是变异产物——轮次 690
- [D-probe-scope-loongarch] loongarch64 probe 只证"指令被执行"，不证"结果正确"——加校验后无法证伪，故不加——轮次 689
- [D-probe-two-stage] probe 的"是否真在跑"必须用毒化 + 强制 ABSENT 两段合证——轮次 689
- [D-toolchain-per-isa] 各 ISA 的实际编译器不同，`-gnu-gcc` 不一定是项目在用的那个——轮次 689
- [D-cited-artifact-missing] 源码引用的度量产物不存在，注释里的"实测结论"因此不可复现——轮次 688
- [D-unguarded-selfclaim] 自检文件注释声称"由 use-counters 捕获"，但无任何断言守护——轮次 684
- [D-repeated-timestamp] 备份脚本必须拒绝覆盖已存在的快照——轮次 684
- [D-macro-generated-symbols] 宏生成的符号会被 `grep '^void name'` 漏掉 → 误判"未埋点"——轮次 682
- [D-inplace-unfalsifiable] CBC 原地加密的断言无法被变异证伪——五个后端都在写入 out 之前完成全部读取——轮次 682
- [D-split-call-covered] CTR 分段调用链的等价性已被计数器终值断言覆盖——轮次 682
- [D-selftest-not-public] 库内自检覆盖 ≠ 公开测试覆盖——轮次 681
- [D-timestamp-collision] 备份脚本复用同一时间戳会静默覆盖已登记的 W3 快照——轮次 681
- [D-keylen-single] 差分测试只跑一种密钥长度，"其他两种密钥走同一代码"是假设不是事实——轮次 680
- [D-implicit-alignment] 依赖编译器给字节数组的默认对齐 = 依赖未文档化的启发式——轮次 679
- [D-test-x-guard] `test -x` 存活校验在下一轮立即生效，阻止了一次误判——轮次 679
- [D-alignment-contract] 未对齐缓冲区从未被测——对齐容错是隐含契约——轮次 678
- [D-tool-self-invalid] 取证工具自身失效（/tmp 被清空）会被误读为被测缺陷——轮次 678
- [D-boundary-zero] 长度循环从 16 起步 → `len=0` 边界从未被测——轮次 677
- [D-symbol-prefix-guess] 取证脚本猜错导出符号前缀 → 误判"四后端缺失实现"——轮次 677
- [D-backend-divergence] 一个后端有私有语义分支，其余四个没有——分支永远不可达且自带未初始化读——轮次 676
- [D-all-red-means-assertion-bug] 所有平台同时变红 = 断言写错，不是六平台同时有缺陷——轮次 675
- [D-mutation-wrong-branch] 变异打在未被执行的代码分支上 → 必然不红——轮次 675
- [D-inout-final-value] in-out 参数的终值是可观测输出，测试必须比对——轮次 674/675
- [D-silent-mutation] 变异"不红"而构建日志被丢弃 → 无法判断是"断言无效"还是"跑了旧二进制"——轮次 674
- [D-ctr-final-value] CTR 测试只验密文不验计数器终值，掩盖了真实的链式缺陷——轮次 674
- [D-gate-layout-blindspot] 编码门只看指令编码，数据结构布局完全裸奔——轮次 673
- [D-gate-format-blindspot] 编码门只覆盖一种指令格式，另一格式的契约完全裸奔——轮次 672
- [D-inferred-branch-missing] 推断"某分支有缺陷"前必须先证明该分支真实存在——轮次 671
- [D-race-window-closed] 竞态变异在没有故障前提的环境下必然"不崩"——轮次 670
- [D-poison-point-invalid] 毒化点被后续写入覆盖 → 毒化静默失效——轮次 669
- [D-fake-test-shim] 测试 shim 指向 portable 内核 → KAT 假绿——轮次 644
- [D-inline-asm-clobber] 内联汇编缺 memory clobber 致状态重排——轮次 644
- [D-fake-test-group] 假测试缺陷成组出现——轮次 645
- [D-test-gap-poly1305] 变异仍绿 ≠ 测试失效，可能是根本没测试——轮次 646
- [D-counter-probe-void] 由包装层自触发的计数器不能证明目标实现被执行——轮次 647
- [D-definition-drift] "portable 降级"不等于"没有内核"——轮次 647
- [D-gate-wrong-extension] 可用性门控绑错扩展 → 加速路径静默失效——轮次 649
- [D-unfalsifiable-test] 无法被变异证伪的断言必须移除——轮次 650
- [D-cpacf-regpair] s390x CPACF 内联汇编三处编码缺陷——轮次 657
- [D-toolchain-not-wired] 有 toolchain 文件 ≠ 已接入 CI——轮次 660
- [D-c8-by-cause] C8 同型排查必须按"缺陷成因类别"枚举，不能按"平台"枚举——轮次 658
- [D-verifiability-per-platform] 同一后端组内各平台的可验证性完全不同——轮次 658
- [D-selftest-coverage-gap] 公开自检 API 未覆盖全部表槽位——轮次 655
- [D-handcoded-kat-vector] 禁止凭记忆硬编码密码学期望向量——轮次 655
- [D-fallback-proof-method] 回退逻辑的正确性必须用"失效+毒化"两段合证——轮次 648
- [D-differential-self-compare] sp4 差分测试可能比较的是同一个函数
- [D-restore-exact-is-not-clean] RESTORE_EXACT 通过 ≠ 基线干净
- [D-single-shot-api-hides-branches] 只测一次性传入会整条分支免检
- [D-mutation-must-terminate] 变异必须仍能让程序终止
- [D-equivalent-mutation-third-kind] 变异有三类，不是两类
- [D-noop-assertions-without-tag] 「接受且 out_len==0」不足以断言 I7
- [D-error-path-invariants] 错误路径的三条不变式必须各自断言
- [D-mutation-binary-staleness] 恢复源码不等于恢复二进制
- [D-error-code-set-diff] 用错误码集合差分找覆盖缺口，比逐函数猜测更有效
- [D-api-symbol-coverage-is-not-enough] API 被「调用」不等于被「验证」
- [D-doc-implementation-drift] 文档承诺的错误码必须在实现里找到返回点
- [D-case-reached-is-not-boundary-pinned] 「分支被走到」不等于「边界被钉住」
- [D-long-script-tail-timeout] 变异脚本尾部的「重建 + 终验」必须拆成独立命令
- [D-sample-equals-wrong-answer] 样本点恰好等于错误答案时会掩盖缺口
- [D-timeout-split-worked] 拆分长命令的改进已落地验证
- [D-existence-assertions-miss-identity] 「非空 / 非 fallback」不能证明映射正确
- [D-source-dir-determines-test-scope] 改动所在目录决定测试范围
- [D-field-nonzero-is-not-field-consistent] 结构体逐字段「非零」不等于「互洽」
- [D-mutation-label-must-match-failure-line] 变异标签必须与失败行一一对应

## [D-mutation-not-applied] 变异未应用会伪装成 GREEN

[尝试] 轮次 725 用 bash 内联脚本做变异，把 `return *a == '\0' && *b == '\0';` 替换成 `||` 版本，输出 `VERDICT: GREEN`，我据此认为该判定已有守护。

[错误] bash 对 `'\0'` 的转义处理使 `s.count(old)` 返回 **0**，文件根本没被改动，随后跑的当然是未变异的实现，于是「全绿」。真正的结果是 RED（重跑后 `FAIL :106/:230`）。**「变异后仍绿」的第四类解释是：变异压根没写进去。**

[下一步] 任何变异脚本必须在替换前断言 `count == 1`；不等时输出 `MUTATION-NOT-APPLIED -> no verdict` 并**禁止给出 RED/GREEN 判定**。含引号或反斜杠的替换串一律走独立 Python 脚本文件，不要塞进 bash 内联命令。

## [D-unobservable-mutation-class] 「不可证伪」是独立分类，不是缺口也不是等价

[尝试] 轮次 725 把 `aead_lower` 的折叠上界 `'A'..'Z'` 改成 `'A'..'Y'`，测试全绿。

[错误] 我一度把它记为缺口。查注册表 30 个名字实际用到的字母是 `ABCEGHILMOPRSTVXY` —— **没有 `Z`**。该变异在当前数据下根本无法通过公开 API 命中，属于「结构性不可观测」，与「等价变异」（两种写法在所有输入上行为相同）不同：它只对**当前数据**不可观测，数据一变就会暴露。

[下一步] 变异仍绿时按四类排查：①实现无缺陷；②变异前提未满足；③等价变异（任何输入行为相同）；④**不可证伪（当前数据/配置下无法触发）**。第④类要给出「为什么触发不到」的具体证据（如字母集统计），并在报告里标注为「不可证伪」而非「已守护」。

## [D-two-samples-cannot-prove-variability] 用两个采样点判断「可变性」在域不连续时出错

[尝试] 轮次 726 判定 `VAR_TAG` 时，用「`aead_tag_len_valid(mode, 4)` 与 `(mode, 16)` 都为真」作为「该模式接受多个 tag 长度」的判据。

[错误] OCB 的合法域是 8..16，**不含 4**，于是被判定为「不可变」，误报 3 条；CMAC 不是 AEAD 模式，`aead_tag_len_valid` 对它一律返回 0，又被误报 2 条；CTR 同理让 `VAR_NONCE` 误报 2 条。共 7 条误报，全是我的判据错、实现无缺陷。

[下一步] 判断「某参数可选多个值」必须**遍历该模式的合法域并计数**，不能采样两个点——域可以不连续或不含采样点。同时必须先确认「该判定函数对这类模式是否适用」（`aead_tag_len_valid` 只描述 AEAD 模式），不适用的域要显式排除，而不是让函数返回 0 去代表「不支持」。

## [D-advertised-bits-need-bidirectional-assertions] 表里声明的能力位要做「当且仅当」断言

[尝试] 轮次 726 之前的测试对 `aead_alg_info.flags` 只断言了 `AEAD_ALG_AEAD` 一位，且只在 `if` 里单向使用。

[错误] 这些位是调用方决定「用哪个 API、怎么准备密钥」的依据。从 CCM 去掉 `VAR_TAG`、从 SIV 去掉 `TWO_KEY`、从 CCP 去掉 `RAW_KEY`、给 GCM 加上 `DETERMINISTIC`，四种错误声明都让 10 个测试全绿。**只断言「该有的位存在」会漏掉「不该有的位被加上」，只断言「不该有的不存在」会漏掉「该有的被删」。**

[下一步] 能力位一律写成双向等价：`((flags & BIT) != 0) == (该模式确实具备该能力)`，右侧用可独立求值的谓词（模式分类、长度域计数），而不是再抄一遍表。

## [D-backend-property-vs-table-property] 后端能力不能写进 per-pair 注册表

[尝试] 轮次 726 留下 `AEAD_ALG_SIMD` 未验证，理由是「取决于当前构建启用了哪些后端」。轮次 727 一度想用「`aead_cpu_has(...)` 推出该行是否有 SIMD」来做双向断言。

[错误] `SIMD` 的文档定义是「has a SIMD backend」，但同一 `(cipher, mode)` 行在 x86 走 VAES、arm64 走 NEON、soft 构建走纯软——它**不是行的属性**。用后端查询去断言行的 flag，会在 x86 构建通过、在 soft/交叉构建失败，制造跨平台脆弱断言。注册表 30 行从头到尾就没设过该位，这本身就是设计事实。

[下一步] 审计描述性表的字段时，先分类：**静态属性**（与构建无关，可精确断言）、**构建相关属性**（同一行在不同构建下有不同真值，只能断言「表不宣称」或改用能力查询 API）、**运行时属性**。构建相关字段若要断言，必须限定 `#ifdef` 到具体后端，否则必然某一平台误报。

## [D-predicate-must-precede-assertion] 判据不明时先推导判据，不要先写断言

[尝试] 轮次 726 把 `STREAMING`/`SIMD` 标为「未验证」而跳过，理由是「判据不明，留待后续」。

[错误] 这个处理是对的，但执行顺序值得记下：轮次 727 的正确做法是**先**逐个核对公开头文件，确定「有没有增量 API」这一客观事实（`aead_aead.h:555-616`、`aead_modes.h:314/374`、`aead_stream.c:817-822`），**再**写断言。若顺序反过来（先写「有 STREAMING 的模式列表」，再去找证据），就会把自己的假设当成契约固化进测试。

[下一步] 新增任何「双向等价」断言的右侧谓词，必须先在实现/头文件里找到独立于注册表的事实来源，并记录其位置。谓词来源不能是注册表自身（那是同义重复），也不能是文档表格（文档可能与实现漂移，见阶段 4bq 的两处不一致）。

## [D-bit-trick-domain-error] 位运算恒等式必须标注成立域，否则只在半边正确

[尝试] `aead_ct_is_zero_u32` 用 `(v - 1u) >> 31 & 1u` 判断「v 是否为零」，注释写的是「1 when v == 0, else 0, no branch」。

[错误] 该公式只在 `v <= 0x80000000` 时成立：从 `0x80000001` 起，`v-1` 的第 31 位仍然为 1，于是函数对 `v ≥ 0x80000001` 全部报「是零」——覆盖 `uint32` 域的约三分之二。三个调用点的实参恰好都 ≤ 0xFF，所以整套测试从未暴露；**「当前不可达」不等于「正确」**。正确写法 `((v | (0u - v)) >> 31) ^ 1` 依赖的是「非零数与其相反数按位或后符号位必为 1」，该性质对全域成立。

[下一步] 审计任何位运算恒等式（`>>31`、`&1`、`|`/`^` 组合）时，必须写出它的**成立域**并检查实参是否可能越域；注释里「no branch」这类实现描述不能替代正确性证明。即使当前调用点不可达，违反自身注释契约仍按缺陷处理，而不是按「无影响」放过。

## [D-public-surface-clean-hides-internal-gaps] 公开面全绿会掩盖内部 helper 的零覆盖

[尝试] 轮次 728 先扫 CPU 公开面 10 个符号，全部有测试，一度准备换方向。

[错误] 同一套扫描扩到内部头部（`aead_internal.h`）后，立刻露出 11 个无测试符号，其中 4 个参与 counter 递增与 tag 比较。**公开面覆盖率是必要条件，不是充分条件**：`aead_ct_is_zero_u32` 被三个函数间接调用，那三个函数都有测试，但 helper 自身的错误行为从未被直接断言，而间接调用点的实参范围恰好避开了错误域。

[下一步] 覆盖率扫描必须同时跑「公开 API」与「内部头部导出的 helper」两层。内部 helper 的测试价值不在于再测一遍上层行为，而在于**独立校验其数学契约**（边界值、全域性质），这正是上层测试因实参范围受限而做不到的。

## [D-mutation-batch-timeout-leaves-source-dirty] 变异脚本超时会静默留下已改坏的源码

[尝试] 一次调用里跑 N 条变异（每条 改源码 → 全仓重编译 → 跑测试 → 恢复），期望拿到 N 条结论。

[错误] 工具调用被硬超时杀掉时，进程死在「已写入变异、尚未执行恢复」的窗口里，源码留在变异态。本轮**连续发生两次**：一次留下 `H2`（丢了 abi 项，sha c3564962），一次留下 `H5`（magic 多了 `^ 1u`，sha e5350749）。两次都没有报错——脚本只是在超时处被摘掉，Shell 返回空输出，"no output" 看起来像"还没跑完"，实际是"跑了一半并被杀死"。若后续直接构建通过，就会把变异态当成实现基线继续工作。

[下一步] (1) 变异脚本必须**一条一调用**，并在写入前用 `sha256 == 基线` 做准入（不匹配就 REFUSE），恢复放在 `finally`；(2) 每次工具调用结束后必须 `sha256sum` 复核源文件等于基线，不等即视为事故并按 `diff <备份>` 定位复原；(3) 绝不用「改头文件 + 全仓重编译」的变异做批量——头文件改动会让几十个目标全部失效，单条就要 40 秒以上。改测 `.c` 实现文件或用最小 target 才可批量。

## [D-inline-python-through-powershell-quoting] 双层引号必然吃掉内联 Python

[尝试] `wsl -d Ubuntu-24.04 -- bash -c "cd /mnt/f/AEAD && python3 -c "import io; ...""`。

[错误] PowerShell 先解析一层，bash 再解析一层，`io.open(p,'w',encoding='utf-8',newline='\n')` 的引号被剥掉，报「参数列表缺少参数」。这类失败在输出里表现为一堆 PowerShell 解析错误而非 Python 错误，很容易误读成"工具坏了"。

[下一步] 任何超过一行的 Python（尤其含引号、反斜杠、`\n`）必须先落到 `.opencode/tmp/*.py` 再用 `python3 <文件>` 调用；shell 内联只允许无引号歧义的单行命令。这条已在 memory 中记录过，本轮复发一次，说明**规则记忆不等于执行习惯**——写命令前必须先判断"这行里有没有第二层引号"。

## [D-w8-trim-deletes-manifest-declarations] W8 裁剪会静默制造 ORPHAN，门禁必须紧跟裁剪运行

[尝试] 按 W8 把 process.md（2201 行）和 discover.md（967 行）裁剪到「保留最近 10 轮 + 标题索引」，依据是「锚 token 一个不丢，全文在备份里」。

[错误] 裁剪后 `MANIFEST` 从 `CLEAN(910)` 变成 `DIRTY`，`orphans` 从 0 涨到 **226**。原因：sp292 的 ORPHAN 判据是「备份的 sha256/前缀是否出现在四记忆文件里」，而**备份声明就写在被裁掉的轮次正文里**——每轮记录开头的「W3 备份锚：`xxx` = `<sha>`」正是唯一声明点。锚块（`==ANCHORS-BEGIN/END==`）是校验器用的另一套 token，跟备份声明毫无关系，所以「锚 token 434→434 不变」给了我一个假的通过信号。

[下一步] (1) 裁剪与门禁必须成对：裁完立即跑 sp292，禁止以「锚计数不变」代替；(2) 备份声明要独立于轮次正文——已改为在 process.md 中插入 `<!-- BACKUP-DECLARATIONS-BEGIN/END -->` 围栏块，由 `w729_decl.py` 从真实备份目录枚举并按 sp292 报告的 ORPHAN 列表机器生成，**禁止手工维护**；(3) 后续裁剪脚本必须把该围栏块列为「不可裁区域」，与锚块同等。机器生成后 orphans 归零、MANIFEST=CLEAN(915)。

## [D-out-of-range-id-resolves-instead-of-failing] 越界枚举值被「查表兜底」静默吞掉，测试钩子因此形同虚设

[尝试] `aead_cpu.h` 声明 poison 后端：「A test that forces it must observe `AEAD_ERR_INTERNAL` on the first call, which proves the dispatch path is live and not bypassed」，测试只验证了 force_poison 返回 OK 与计数表可读。

[错误] 实测 armed 后 `aead_gcm_seal` / `aead_ccm_seal` / `aead_eax_seal` / `aead_ocb_seal` **全部返回 `AEAD_OK`**。`aead_ops_for()`（`aead_dispatch.c:533`）的判据是 `id >= AEAD_BACKEND_TABLE_LEN || table[id] == NULL` 就返回 `&aead_soft_ops` —— 这个兜底对「AUTO/未编译后端」是正确设计，但它同时把 **poison(255) 这个从未打算可用的 id** 变成了「可用」。四个模式走 `aead_cipher_ref_init_raw()` 拿表，那条路径上没有闸门，于是钩子只在 block/MAC/CCP 三个家族生效。更糟：把 `aead_backend_is_poison()` 改成恒返回 0，整套 90 个测试仍全绿 —— **没有任何测试处于 armed 状态调用过入口**。

[下一步] (1) 测试钩子必须在实现处留一个「唯一闸门」而不是散落在各模式：`aead_cipher_ref_init_raw()` 是四个 AEAD 模式拿内核表的唯一路径，闸门放这里一处即可覆盖全部；(2) 凡「查表兜底」的 form，必须区分「回退到安全默认」与「拒绝非法 id」——越界/哨兵值必须拒绝，只有 AUTO 才允许兜底；(3) 断言钩子契约时必须调用真实入口并断言状态码，只断言钩子自身的返回值（`force_poison() == OK`）等于没测。

## [D-latch-in-header-vs-global-arm] 钩子状态若 latch 进上下文，disarm 后旧上下文必须仍然被拒

[尝试] 补测时先写 disarm 后「服务恢复」，打算断言旧上下文重新可用。

[错误] 实测 disarm 后同一上下文仍返回 `AEAD_ERR_INTERNAL` —— 这是**正确行为**：poison id 在 `aead_hdr_init()` 时被写进上下文 header 的 `backend` 字段，它描述的是「这个上下文是用哪个后端构造的」，与当前全局是否 armed 无关。若 disarm 后旧上下文突然可用，说明判定读的是全局标志而非 latch，那就存在「同一上下文在不同时刻行为不同」的状态不一致。

[下一步] 两条都要测：disarm 后**旧上下文仍拒**、**新建上下文恢复服务**。只测后一条会放过「判定读全局而非读上下文」的实现。

## [D-fastest-backend-vs-forced-backend] 「本机最快」查询不读钩子状态，钩子契约在它之上必然失效

[尝试] W730 修好 `aead_cipher_ref_init_raw()` 后，我以为 poison 契约已经全覆盖，因为它「是所有 AEAD 模式的唯一路径」。

[错误] 不是唯一路径。`aead_ops_for()` 有 **18 个**调用点，逐个核对后 12 个没有闸门。GHASH 家族走的是另一条：`aead_ghash_init()` 用 `aead_backend_best()` 决定 latch 的后端，而 `aead_backend_best()`（`aead_cpu.c:851`）只返回全局最优 id，**从不查询 arm 状态**。于是 armed 后 `ghash_init` 照常成功，`ghash_update` 照常算出结果（实测两者 rc=0）。原代码把这个差异写成「KNOWN LIMITATION，只影响 AEAD_FORCE_BACKEND」，但 `aead_cpu.h` 对 poison 的措辞是「every context created afterwards latches it」——**两条契约冲突时，只有被测试覆盖的那条会被执行**。

[下一步] (1) 修复钩子契约时禁止凭「找到了唯一汇聚点」收工，必须用「枚举所有资源获取点 × 检查是否读钩子状态」的矩阵，`aead_ops_for()` 这类底层 primitives 的每个调用者都要过一遍；(2) 「查询最优 X」与「查询被强制/被毒化的 X」必须是两个不同的函数，且前者的每个调用点都要显式判断「这里是否应该受钩子影响」——本例 `aead_init.c:55` 的特性上报确实不该受影响，而 `ghash_init` 该受影响。

## [D-guard-without-assertion-is-gone-with-next-edit] 加了闸门但没写断言 = 下次改动必被删

[尝试] 给 `aead_ghash_update` / `update_strict` / `final` 三处都加了 poison 闸门，测了 `update`，认为三处形态相同、测一处即可。

[错误] 变异 R4（只删 `update_strict` 的闸门）首轮判 **GREEN**——测试对这条路完全没有感知。三处闸门是三次独立的「有人改这里时会不会被发现」的机会，测一处等于把另外两处的存活押在「没人会碰」上。补测后同一变异转 RED。这类假测试比没写测试更危险：它让覆盖率报告显示已覆盖。

[下一步] 闸门修复的验收判据不是「闸门存在」，而是「逐个闸门被单独删除时都有一条第它名字的断言变红」。一次改 N 处就至少要有 N 条能分别命中的变异（或一条能分别命中 N 处的断言组合）。

## [D-printf-arg-order-fakes-a-defect] 同一实参列表里既改状态又读状态，会凭未定义求值顺序造出假缺陷

[尝试] 用探针验证「armed 时 key 上下文是否 latch 到 poison」：`printf("[armed] key_init rc=%d backend=%d\n", (int)aead_key_init(&k, ...), (int)aead_key_backend(&k));`

[错误] 打印出 `key_init rc=0 backend=0`。我据此推断「armed 时 latch 了 `AEAD_BACKEND_AUTO`，违反 `aead_dispatch.c:7` 的 D2 规则」，差点把它记成第四个真实缺陷。实际是 C 标准不规定实参求值顺序，`aead_key_backend(&k)` 先于 `aead_key_init()` 执行，读到的是刚 `memset` 的零值。改成「先 init、存局部、再打印」后得到正确值 255。**探针本身产生了它要测量的那个错误**。

[下一步] 探针里任何「调用 → 读回」的验证，必须显式分成两条语句并用局部变量承接返回值；禁止把状态变更与状态读取写进同一个函数调用的实参列表（printf/assert/宏皆然）。这条在 C 里适用于所有 API，不只是本库。

## [D-implicit-range-check-as-guard] 隐式防线能挡住 bug，但「为什么安全」必须写下来并测出来

[尝试] W731 把 `aead_stream.c` 的 5 处无 poison 闸门的 `aead_ops_for()` 调用点列为「待验证可达性」。

[错误] 它们其实**是安全的**，但不是因为闸门：`aead_stream_init()`（`aead_stream.c:872`）先问 `aead_backend_has_table(backend)`，而 `aead_dispatch.c:523` 对 `id >= AEAD_BACKEND_TABLE_LEN` 返回 0，poison=255 越界即被拒（实测 -7）。这是一条为别的目的（「该后端是否编译进本构建」）写的范围检查，顺带挡住了 poison。问题在于：**没有任何测试说出这个依赖**。任何一次「`has_table` 与 `aead_ops_for` 的兜底重复了，删掉前者」这类合理化重构，都会让 poisoned key 静默穿过全部块模式。

[下一步] 判「某路径安全」时，必须区分三种安全：①有显式闸门 ②有隐式防线 ③靠调用方自觉。第 ②种必须补一条断言把防线钉住（本例：R7 删 has_table → 三条断言 RED），否则它在下一轮重构里就等于不存在。第 ③种不得判为安全。

## [D-forged-header-reachability] 「正常 API 不可达」不等于「不会发生」，但修复优先级取决于谁能构造它

[尝试] 为确认 `aead_stream.c` 的 5 处无闸门调用点是否真会用到 poison 后端，复制一个合法上下文、只改 header 的 `backend` 字节为 0xFF 再调 `aead_stream_update`。

[错误] 返回 **rc=0**，即那 5 处确实会正常使用 poison 表（`aead_ops_for` 越界兜底到 SOFT）。但这条路径要求调用方自己写坏 header：`magic`/`abi`/`kind` 三项仍须保持合法才有意义，正常的 `aead_stream_init` 永远产生不了这个状态。

[下一步] 对「仅能由调用方破坏不变量才可达」的缺口，处理方式是**记录并给判据**，不是立即补闸门：①在 SPEC/注释里写明「header 的 backend 字段被视为由 init 独占写入，调用方不得改写」；②若要防御，闸门应加在唯一读取点（`stream_encrypt_block` 等），而不是在 5 个上层入口重复。本轮选择只钉住 init 侧的隐式防线，因为公开 API 无法构造该状态，加了闸门也无测试能证伪（不可证伪的代码不写）。

## [D-guard-copies-refusal-not-bookkeeping] 照抄一道闸门时只抄了「拒绝」，漏抄了「记账」

[尝试] W730/W731 修 poison 缺口时，照着库里既有闸门的形状写：`if (is_poison(b)) { return AEAD_ERR_INTERNAL; }`。

[错误] 既有闸门其实都是两行——`aead_backend_note_use((aead_backend)h->backend); return AEAD_ERR_INTERNAL;`（`aead_block_api.c:69`、`aead_mac_api.c:139`、`aead_chacha20.c:369`、`aead_poly1305.c:276/356`、`aead_xts.c:125/151`）。我把「拒绝」抄全了，「记账」整条漏掉。后果：`aead_cpu.h:158` 承诺 poison 的「every kernel increments its counter」，实测 7 条路径（4 个 AEAD seal + ghash_update + cmac_update + ctr_crypt）的 `counts[AEAD_BACKEND_AUTO]` delta **全为 0**。这个计数不是装饰：它是「这次失败来自分派路径」与「这次失败来自更早的参数检查」的唯一区分手段，正是钩子存在的理由。

[下一步] 复制一份既有实现时，必须先完整读出它的**全部**语句（含副作用调用），再逐句决定是否保留；禁止按「语义骨架」重写。判据：新增代码里每个 `return <error>` 前，必须核对源实现同一位置是否也有副作用调用。本轮反例的具体形态是「只看了 if 的主体是否为 return，没看 return 之前还有什么」。

## [D-same-shape-3x-only-one-asserted] 第三处同形态闸门、第二次只写了一处断言

[尝试] 给 `aead_ghash_update` / `aead_ghash_update_strict` / `aead_ghash_final` 三处加了**逐字相同**的闸门，补测时在 `update` 上加了计数断言，认为另外两处「文本一样，肯定一样」。

[错误] 变异 S3b（只删 `ghash_final` 的 `note_use`）首轮判 **GREEN**。这是**同型错误的第二次**：W731 的 R4 已经因为「只断言了 update、没断言 update_strict」被我判过一次假测试。两次都是「三处同形态 → 只测一处」。根因不是记性差，而是这类闸门的复制成本极低、断言成本也极低，于是「测一处」永远显得划算。

[下一步] 定一条机械判据并写进验收流程：**一次改动 N 处同形态代码，就必须产生 N 条能分别命中的断言**（用「删掉第 k 处、只有第 k 条断言变红」验证）。禁止用「文本相同」作为省掉断言的理由——文本相同恰恰是变异无法区分它们的原因。

## [D-test-pinned-the-defect] 测试把 bug 钉成了契约

[尝试] `tests/soft/test_core_utils.c` 原有一行 `AEAD_CHECK_EQ_U64(aead_backend_selftest((aead_backend)99), AEAD_ERR_BACKEND_UNAVAILABLE);`，看起来是「越界 id 返回不可用」的合理断言。

[错误] 它把缺陷固化成了契约。三处文档都写「未编入 → `NOT_SUPPORTED`」，而实现因为分支顺序（先 available 后 NOT_SUPPORTED）把一切未编入的 id 都报成 UNAVAILABLE。这条断言不但没发现，还**主动要求**这个错误答案——修好实现后它立刻变红，看起来像「修复破坏了测试」。凡「断言的具体值与文档不符」时，必须回查文档而不是回退实现。

[下一步] 新增/修改断言前必须确认它的**期望值来源**：①文档明文；②可推导规则（如本例改为由 `compiled()`/`available()` 推导）；③实测快照（最弱）。第③种必须标注「当前实现行为，非契约」，否则下一个人会把快照当契约维护。

## [D-two-error-codes-need-a-reachable-discriminator] 两个错误码的区分若不可达，测试就永远只能证明其中一个

[尝试] 修好 `aead_backend_selftest` 的分支顺序后，用变异 U2（把 `UNAVAILABLE` 与 `NOT_SUPPORTED` 对调）验证新测试。

[错误] U2 判 **GREEN**。原因不是测试弱，而是**本构建里这两个分支不可能同时可达**：本机 `compiled=1` 的后端（SOFT/AESNI/AVX2/VAES/AVX512/GFNI）恰好全部 `available=1`，所以「编入但跑不了」这一支永远不走。测试能覆盖该分支的唯一前提是构造出 `compiled=1 && available=0` 的状态，而 `available()` 由真实 CPU 决定。

[下一步] 判「变异 GREEN」时必须先分类：①假测试（断言缺失）②等价变异（改动无行为差异）③**不可证伪**（分支在当前环境不可达）。只有①需要补测。②③要写进报告并给出「什么条件下可证伪」（本例：在缺少 AES-NI 的 x86 机器上跑，或提供可伪造 CPU feature 的测试钩子）。禁止把②③笼统记成「已通过」。

## [D-reference-wording-defeats-error-code-diffing] 文档用「as above」引用时，任何差集脚本都会误报

[尝试] 用脚本比对「文档 Errors 单元格列出的错误码集合」与「实现 `return` 语句里出现的错误码集合」，想自动找出双向遗漏。152 个函数命中 27 个候选。

[错误] 25 个是误报，全部因为文档用了引用式措辞：`as above, plus AEAD_ERR_LENGTH_LIMIT`（`aead_keywrap.en.md:67`）、`the same as the corresponding pure variant`（`aead_pq_sig.en.md:206`）、`plus backend errors from aead_key_init`。这些单元格**本身不列举**完整的码集，脚本读到的是空集或子集，于是实现里的一切都成了「文档没写的」。

[下一步] 这类差集脚本必须先分类单元格形态：①完全列举 → 可比；②含 `as above` / `the same as` / `plus …` → 必须沿引用链解析到被引用的那个函数，否则**跳过并计数**，不能当空集处理。跳过数必须打印出来，否则「25 个误报」会被读成「25 个真缺陷」。人工复核 27 个候选花了整轮，其中 92% 是脚本噪声——**先做形态分类再比对，比事后人工筛便宜一个数量级**。

## [D-same-type-check-stopped-one-branch-short] 同一张契约表有多个分句时，只核了第一条就等于没核

[尝试] 上一轮（734）核对 `aead_backend_selftest` 的三处描述，确认「未编入 → NOT_SUPPORTED」这条与实现不符并修复了它。当时把这张表视为「已核对」。

[错误] 同一张表还写了另外两个返回码。其中 `AEAD_ERR_INTERNAL`（内核不匹配）被 734 的 V1 变异证明了，但 `AEAD_ERR_INVALID_ARG`（AUTO 走该码，`aead_core.c:422`）**三处描述全都漏写**，直到本轮换维度扫描才暴露。我把「核对过这张表」当成「这张表的每一条都核对过」。这是本轮之前已存在的偏差，不是新引入的。

[下一步] 核对一张多分句契约表时，必须逐分句建索引并逐条打勾（返回码 A/B/C/D 各自对应实现行号与测试断言），禁止以「这张表看过了」收口。凡表格单元格含多个逗号分隔的错误码，逐个码都必须能追到：①实现里一处 `return` ②一条会真正触发它的测试。缺任一即为未核。

## [D-sentinel-equals-mutant-value] 「输出不被改写」的哨兵若等于变异会写入的值，断言就是瞎的

[尝试] 为 `aead_backend_from_name` 补「失败时 `*out` 不被改写」的断言，用 `aead_backend parsed = AEAD_BACKEND_AUTO;` 作初值，断言失败后 `parsed` 仍是 `AEAD_BACKEND_AUTO`。

[错误] 变异 N3 在拒绝前插入 `*out = AEAD_BACKEND_AUTO;` 后，测试判 GREEN。原因不是断言缺失，而是哨兵值与变异写入值**恰好相同**，两者不可区分。`AEAD_BACKEND_AUTO` 是最自然的初值（它就是 0），也因此是最差的哨兵——它同时是「未初始化」、「典型错误写入值」和「合法返回值」。

[下一步] 「输出参数不被改写」的断言必须选一个**实现绝不可能在错误路径写入**的值作哨兵：①若枚举有哨兵语义，用「最后一个合法 id」；②更稳妥的是用两个不同哨兵各测一次（本轮改为「枚举中最后一个非 AUTO/SOFT id」+ `SOFT`），任一被改写都会红。判据：问自己「变异最可能写什么值」，哨兵必须不是它。

## [D-edit-anchor-matched-two-places] 用一行裸 `return X;` 当替换锚串会改错函数

[尝试] 用 `edit` 把 `aead_cpu.c` 里 `aead_backend_from_name` 的 `return AEAD_ERR_INVALID_ARG;` 改成 `NOT_SUPPORTED`，oldString 就是那一行裸 return。

[错误] 该文件里 `aead_backend_force` 也有一行 `return AEAD_ERR_INVALID_ARG;`（上轮刚加的边界闸门）。工具匹配到**另一处**，把 `aead_backend_force` 的闸门体替换成了大段注释加 `return NOT_SUPPORTED`，于是该函数在 `switch` 前就无条件返回 `NOT_SUPPORTED`——`aead_backend_force(AUTO/SOFT)` 全部失效。构建仍然零警告，只有测试变红才暴露。

[下一步] `edit` 的 oldString 必须自带**唯一上下文**（至少包含函数名或上下 3–5 行）；禁止用裸 `return`/裸赋值/裸 `}` 当锚串。改完必须 `read` 回目标区域确认，并 grep 一次「该模式还剩几处」，数量与预期不符即停。

## [D-delegated-check-invisible-to-body-scan] 检查被委托给子函数时，扫函数体永远看不见它

[尝试] 写脚本扫「文档 `Parameters` 单元格声明的约束，函数体是否有对应守卫」，用「函数体内是否出现 `%=` / `>=` / 字面量 16|24|32」作判据。命中 158 条候选。

[错误] 158 条**全是误报**。典型：`aead_aes_kw_wrap` 的文档说 `kek_len` 必须是 16/24/32，函数体里确实没有这三个字面量——但它在 `:194` 调 `kw_cipher(kek_len) == AEAD_CIPHER_NONE`，而 `kw_cipher()`（`:36-44`）正是 `case 16u/24u/32u` 的 switch。检查存在，只是被**委托**了一层。同类还有 `aead_aes_kw_wrapped_len` 的长度换算、`aead_pkcs7_pad_len` 的块对齐。

[下一步] 静态扫「参数约束是否被执行」时，判据不能只看函数体直属文本，必须**沿一层调用展开**：收集函数体里调用的所有本地 helper，把它们的函数体并入搜索范围。等价地：搜「该参数是否被 pass 给任何接受它的本地函数」。只做单层扫描时，任何「校验函数/换算函数/查表函数」模式都会变成假阳性。这条同时也是上一条 `[D-reference-wording-defeats-error-code-diffing]` 的同族：**静态分析的每一次"没找到"都必须先问"我是不是没看该看的地方"**。

## [D-diagnostic-only-path-never-tested] 只用于诊断输出的映射表，在非本机架构上永远测不到

[尝试] 审计后端名字表，发现 `core_backend_names_and_parse` 的 `names[]` 只有 8 项，而 `aead_backend_name()` 实现了 13 个 case。

[错误] 五个 SP4 后端（RISCV64/PPC64LE/S390X/MIPS64/LOONGARCH）的拼写从未被任何断言检查过。它们在本机 `compiled=0`，不会被调度，`aead_backend_selftest` 也走不到它们——**整个测试套件对它们的存在是"沉默"的**。这些名字唯一的消费者是 `aead_dispatch.c:643` 的诊断打印，所以一旦拼错，行为完全正常、日志静默失真。

[下一步] 对「纯枚举映射」型函数（name↔id、status→string、mode→string），即使本机只走其中一条分支，也必须①遍历**全部枚举值**②断言条目数 == 枚举上界③断言两两不同④断言没有一项映射到 fallback 值（如 `"unknown"`）。这四条合起来才能在单机上把「非本机分支」固定住。判据：函数里出现 `switch (enum)` 且含 `default:` 时，就该有这样一个覆盖全枚举的测试。

## [D-case-name-in-tests-is-a-weak-judge] 「常量名在测试里出现过」不等于「该分支被断言过」

[尝试] 用「`case` 标签的常量名是否出现在 tests/ 全文」判断枚举映射表的分支覆盖，11 张表全部 `missing=(none)`，据此得出「无缺口」。

[错误] 判据太弱。常量名出现在测试里可能只是：①作为参数传给别的函数（`aead_digest_name(k->alg)` 出现在 CHECK_MSG 的格式化参数里，根本没断言返回值）②出现在注释或数组初始化里 ③被断言了但只断言「非 NULL」而非「等于期望字符串」。这三点下判据都判「已覆盖」。

[下一步] 「分支被覆盖」的判据必须看**该分支的返回值是否被比对**：`strcmp(f(X), "expected")` 或 `== 0` 形式，且期望字符串必须能追溯到文档/头注释。弱判据（名字出现过）只配用来排除「完全零覆盖」，结论里必须写明「已排除零覆盖，未证明断言强度」，禁止升格成「无缺口」。

## [D-passed-as-a-message-is-not-asserted] 返回值只作为失败消息的参数出现时，它从未被断言

[尝试] 审计 `aead_extra_name()` 的覆盖。`grep aead_extra_name tests/` 有 20 处命中，`test_aead_extra.c` 里还有一个 `for` 循环遍历全部 8 个算法并断言「非 NULL」「不等于 fallback」，看起来覆盖充分。

[错误] 20 处全是 `AEAD_CHECK_MSG(st == AEAD_ERR_OK, aead_extra_name(alg))` —— 名字是**失败时打印的消息**，不是被检查的对象。循环里的两条断言对**任何**非 fallback 的拼写都成立：8 个算法全叫 `"AEGIS-128L"`、或叫 `"xyz"`、或尾部带空格，测试都绿。更糟的是这种写法**看起来比实际强**：它遍历了全部枚举值，给人一种「全枚举已覆盖」的印象。

[下一步] 判据必须是「该调用的返回值进入了断言的真值位置」（`strcmp(f(x), "...") == 0`、`== expected`），而不是「字符串 f(x) 出现在文件里」。`AEAD_CHECK_MSG(cond, f(x))` 是**诊断装饰**，一律不计入覆盖。用脚本统计时，必须区分「作为 `strcmp`/`==` 的左值或右值」与「作为最后一个参数」。

## [D-unique-and-nonfallback-cannot-see-whitespace] 「唯一 + 非 fallback」抓不到尾部空白这类污染

[尝试] 为 `aead_extra_name()` 设计结构性断言，因为文档没有承诺具体拼写。用「8 个名字两两不同」+「没有一个等于 fallback」两条，认为足以覆盖所有错误模式。

[错误] 变异 Q5 把 `"AEGIS-256X2"` 改成 `"AEGIS-256X2 "`（尾部一个空格）→ 仍然唯一、仍然不是 fallback，**测试全绿**。这类「内容对但被污染」的错误在日志里完全看不见（`printf("[%s]")` 才看得出来），却会让任何精确比较失败。

[下一步] 显示名称/标识符型字符串的结构性断言至少四条：①枚举完整（条目数 == 枚举上界）②两两不同 ③不等于 fallback ④**无首尾空白**（`nm[0]` 与 `nm[len-1]` 都不是空格/制表符），外加 `len != 0`。第④条是「唯一 + 非 fallback」的必然盲区，且它可以从「这是个给人看的名字」直接推导，无需硬编码拼写。

## [D-three-lists-one-truth] 同一份事实被三处独立维护时，必然已经分叉

[尝试] 审计 `aead_digest_name` 的拼写覆盖。以为问题只是「测试没断言字面量」，于是去看实现表与文档。

[错误] 实际上有**三份清单**各自独立存在：`include/aead/aead_digest.h` 的枚举（18 项）、`src/soft/digest_api.c:43` 的实现表（18 项，顺序一致）、`docs/api/aead_digest.*.md` 的算法表（**17 项**）+ 同一文件 Returns 行的名称列表（**18 个名字，但含 none/unknown，真实算法名只有 16 个**）。三者已经分叉：文档算法表漏 SM3，文档名称列表漏 SM3 与 Ascon-Hash256，而底部的「17 algorithms」连数都是错的。现有门禁 `check-doc-enums.py` 只校验**代码块里内联的 typedef**，对 Markdown 表格形式的三份清单无任何约束。

[下一步] 发现「枚举 + 实现表 + 文档表」同时存在时，必须把它当作**同一份事实的三个副本**，先写脚本做三方差集（本轮 `w739_count.py`：解析 enum / 解析表项 / 解析文档表格与 Returns 行），再做任何断言。只补测试是治标的——测试钉住了实现，文档仍会漂移。根治办法是加一个门禁：文档表格的行集合必须等于枚举的成员集合（这正是 `check-doc-enums.py` 对代码块做的事，只是没人给它加表格形态）。

## [D-order-assertion-caught-my-own-table] 「下标必须等于枚举值」的断言先抓住了我自己写错的表

[尝试] 为 `aead_digest_name` 写全枚举断言表 `kn[]`，同时断言 `kn[k].alg == k`，目的是钉住「表必须按枚举值升序、无遗漏」（任何遗漏都会让后续下标错位）。

[错误] 第一次提交时我把 `AEAD_DIGEST_NONE`（值为 0）排在数组**最后**，于是从 k=0 起连续 7 条 `kn[k].alg == k` 全红。实现完全正确，是我的表写错了。若没有这条断言，测试依然全绿——因为它只 strcmp 名字，顺序无所谓。

[下一步] 全枚举断言表除了「每项 strcmp 到期望值」，必须再加一条「`table[k].id == k`」。它同时钉住三件事：没有遗漏、没有重复、顺序即枚举值。这样「补表时忘了某一行」和「补表时插错位置」都会立刻红，而不是靠人眼数行数。附带的好处：它能抓住写表的人（本例是我自己）。

## [D-new-gate-must-be-tested-against-the-old-bug] 新门禁必须先跑一遍「它本该抓到的那个历史缺陷」

[尝试] 新增 `check-doc-enum-tables.py` 后跑出 `RESULT: PASS -- 44 tables agree`，我据此认为门禁可用。

[错误] PASS 什么也证明不了——它可能只是因为规则写得太松（甚至永远返回 0）。真正的验收是：把轮次 739 修掉的那个缺陷**重新注入**，看门禁是否红。变异 T1（删掉 `aead_digest.en.md` 的 SM3 行）确实 RED，而且同时命中「缺成员」和「en/zh 分歧」两条独立规则。若不做这一步，一个恒真门禁会和真门禁长得一模一样。

[下一步] 任何新门禁的验收清单：①对**当前树**必须 PASS；②对**它声称能抓的历史缺陷**注入后必须 RED（最好用真实发生过的那一个，而不是自己编一个）；③对**合法但风格不同的写法**必须 PASS（本轮首版的 8 处误报就是这个的反例）；④接入聚合脚本后，聚合输出里的门数要变化。四条缺一即未验收。

## [D-gate-fires-on-legit-style] 门禁的假阳性比没有门禁更糟

[尝试] 首版 `check-doc-enum-tables.py` 的规则是「表格若含某枚举成员，就必须列全该枚举的所有成员」。跑出 8 处 FAIL。

[错误] 8 处全是正确的文档写法：`aead_aead_extra` 用 `AEAD_EXTRA_AEGIS128X2` / `_X4` 合并行、`aead_pq_slhdsa` 用 `A` … `_256F` 区间、`aead_ecc`/`aead_pubkey` 故意不列 `_NONE`/`_COUNT` 哨兵。若就这样接入，它会把「用心写的文档」判成错误，逼后续维护者要么改坏文档、要么加白名单——两者都会腐蚀门禁。

[下一步] 写「完整性」类门禁时，必须先枚举**合法的省略写法**并显式豁免：合并行（`A` / `_B`）、区间（`A` … `_B`）、哨兵（`*_NONE`/`*_COUNT`）。豁免要基于**形态**（行内是否出现 `...`/`…`/` / `），不能基于文件名白名单——白名单会随着文档增加而腐烂。判据：门禁 PASS 必须对「人写的、正确的文档」无条件成立。

## [D-lost-memory-block-detected-by-audit] 记忆裁剪丢的不只是正文，还有别的脚本依赖的结构块

[尝试] 轮次 740 运行 `scripts/audit_delivery_gaps.py` 作为附带检查，发现 2 条长期 FAIL，指向 `plan.md` 的「诚实边界（长期）」块。

[错误] 该块在轮次 628 的记忆压缩中整块消失，之后 100 多轮无人发现——因为 W8 的自检只查「锚 token 数」「备份声明 MANIFEST」，不查**其他脚本是否依赖某个具体段落**。更隐蔽的是恢复时的两个坑：①门禁用 `find("\n### ", b0)` 定块尾，块后无 `###` 时 `b1=-1`，块被读成 0 字符；②恢复的块里若出现「真机 ASan」字样，会触发另一条「该桶不得含此类词」的判据。

[下一步] W8 裁剪前必须跑一遍所有**会读取记忆文件**的脚本（`audit_delivery_gaps.py` 就是其中之一），把它们的 FAIL 当作「裁剪契约」而非「无关告警」。恢复丢失块时，必须先用备份确认它当年存在、再复核块内断言今天是否仍成立（本轮三个桶都用 `grep` 复核过），最后**复跑依赖它的脚本**直到 FAIL 归零。

## [D-control-needs-the-other-rules-silenced] 对照实验里没消掉的规则会冒充你的证据

[尝试] 想证明「门禁只检查第一个枚举」是真实漏洞。做法：往 `aead_pq.en.md` 注入一张混装表（`aead_pq_kem` 完整 + `aead_ecc_curve` 只列 X25519），然后用**旧逻辑**跑门禁，期望 GREEN（漏检）。

[错误] 旧逻辑判 **RED**，输出里只有一条 `aead_pq.en.md vs aead_pq.zh.md: table rows differ`。失败原因是**规则 4（en/zh 一致性）**——我只改了 en，没改 zh。若我只看「RED/GREEN」这个总判定，结论会是「旧逻辑本来就能抓到，不用修」，而这条 FAIL 与「多枚举」毫无关系。门禁有四条规则，任何一条都能让总判定变红。

[下一步] 做对照实验时，必须先把**除被测规则外的所有规则**的影响消掉（本例：把同一张表同时注入 en 和 zh，使一致性规则恒成立）。判定时必须读**具体的 FAIL 行**，确认它是你研究的规则产出的；只看 exit code 会被别的规则冒充。改完后第二次实验给出决定性证据：新逻辑 RED（点名 `omits AEAD_ECC_X448...`），旧逻辑 GREEN。

## [D-zero-occurrence-defect-still-worth-fixing] 「当前零触发」不等于「不该修」

[尝试] 扫描全部 58 份文档后得出「横跨多个枚举的表格为 0 张」，因此这个门禁漏洞今天是**不可触发**的。

[错误] 差点据此判定「无需修复」。但「今天没有这种表」与「门禁在遇到这种表时会漏检」是两件事：后者是逻辑缺陷，前者只是暂无输入。文档会增长，混装表是自然写法（TLS 版本 + 记录上限、PQ 算法 + 曲线）。修复成本只有一行，而漏检的代价是一整类缺陷无声通过——轮次 739 的 SM3 就是这么漏的（当时也是「没人写过这种表」）。

[下一步] 判据：结构性的漏检（某条分支永不检查）即使当前零输入也应修复，并用**构造输入**证明修复有效；纯风格问题、无输入可能的分支才可以用「不可达」结案。区分开这两者，别把「暂无输入」写成「无需处理」。

## [D-green-mutation-may-be-partial-not-weak] 变异 GREEN 的第五种解释：变异只覆盖了部分路径

[尝试] 毒化 `aead_xts_ce_bulk`（aarch64 XTS 内核）。X2 让 8-lane 主循环永不进入（`while (0 && ...)`），跑 parity 测试 → **GREEN**。按以往分类，GREEN 意味着「假测试」或「等价变异」。

[错误] 两者都不对。该内核有**两段循环**：8-lane 主循环 + 尾部单块循环 `while (off + 16u <= len)`。关掉主循环后，尾部循环仍把所有块逐块处理完，输出完全正确——所以 GREEN 是**实现正确**的结果，测试没有缺陷，变异也只破坏了一条路径。若不看内核结构就下结论，会误判测试并去「修」一个不存在的假测试。

[下一步] 变异仍绿时必须先读被改函数的结构，确认变异是否真的**改变了对外行为**：①有兜底路径吗（尾部循环/标量回退/分派 fallback）②变异后走的是哪条。判据是补一个**互补变异**：X2 关主循环（GREEN）、X4 关尾部循环（RED）——两者对照才能证明「主循环被禁时由尾部正确兜底」，而不是测试瞎了。

## [D-archive-note-goes-stale] 档案里写的「已知缺口」会随着修复而悄悄变成假信息

[尝试] 审计 `AEAD_CHECK(1)` stub 时读到 `tests/arm/RECOVERED_TESTS.md`：「真实缺口 #1：`aead_xts_ce_bulk` 已接入分发但无真实测试」，并据此准备补测试。

[错误] 该结论早已过期——SP157 就把 `AEAD_BACKEND_NEON` 加进了 `test_xts_backend_parity.c:44` 的 `k_backends[]`。档案文件是「恢复时的静态记录」，没有任何门禁校验它随代码演进而更新；后续轮次修好了缺口却没回头改档案，于是档案继续声称「无人测试」。若直接照它去补测试，会写出一套重复覆盖。

[下一步] 读到「已知缺口 X」类档案记录时，必须先 grep **当前树**确认 X 是否仍然成立（本轮：`grep aead_xts_ce_bulk tests/` 立刻看到 parity 测试的注释），再决定是否动手。缺口一旦修复，必须回写档案并标注轮次与取证方式——否则下一个人（或下一轮的我）会重复整段工作。

## [D-test-name-does-not-imply-kernel] 差分测试全绿，不代表被测内核被执行过

[尝试] 毒化 `aead_gcm_ce_fused`（aarch64 融合 GCM 内核）后跑 `test_arm_kat_diff`，输出 `GCM vectors compared: 15` + `[ OK ]`，判 GREEN。差点据此认为「这是假测试」。

[错误] 真正原因是**调用条件**：`src/aead/aead_gcm.c:383` 只在 `fused_len = nbytes & ~511u != 0` 时调用融合内核，即输入必须 >= 512 字节。而 `tests/vectors/kat_gcm.h` 的 18 条向量最长只有 64 字节，`test_arm_kat_diff.c:36` 的 `DIFF_MAX` 也只有 256——**结构上永远进不去**。「15 vectors compared」是真实的，但它们全部走另一条路径。测试名里有 GCM、有 NEON、有差分，抵不过一条 512 的门槛。

[下一步] 判「测试覆盖某内核」必须同时满足：①测试确实用该后端；②输入落在该内核的**启用区间**（阈值/对齐/最小长度）。做法：读分派点的条件表达式，把阈值抄下来，再查测试的最大输入。本轮阈值 512 vs 测试最大 64 —— 差 8 倍。补测时按阈值上下取点（511/512/513）而不是随便取个大数。

## [D-shell-heredoc-eats-source-code] shell heredoc 写源码会被宿主 Shell 先吃掉一层

[尝试] 用 `wsl bash -c "cat >> tests/arm/test_arm_kat_diff.c << 'ENDOFTEST' ... ENDOFTEST"` 追加一段 C 代码。

[错误] 命令从 PowerShell 传给 WSL 的过程中，`$`、反引号、引号被 Windows 侧先解释了一遍，heredoc 分隔符也没被识别，结果文件被写到一半就截断（sha 从 b617e7e0 变成 b0c7cea0，行数 336→365 且内容破损）。若没有 W3 备份和动手前的 sha 记录，这段 336 行的差分测试就丢了。

[下一步] **向源码追加内容一律用 write 工具写独立片段文件，再用 `cat 片段 >> 目标`**，禁止把 C/C++ 代码塞进 shell heredoc（双层引号 + 变量展开 + 分隔符识别三重风险）。动手前先记 sha，写完立刻复核 sha 与行数；变更后先编译，编译失败优先怀疑写入损坏而不是代码逻辑。

## [D-table-slot-without-caller] 表里接了内核，不等于有人会调它

[尝试] 毒化 `aead_poly1305_neon` 后跑全部六个相关测试，期望至少一个变红。

[错误] 六个**全 GREEN**。真正原因不是测试假，而是这个内核**根本没有调用者**：`aead_poly1305()` 走 init/update/final（`init` 里硬编码 `AEAD_BACKEND_SOFT`），ChaCha20-Poly1305 用自己的增量状态，全仓只有 `src/sp4/sp4_selftest.c` 读 `ops->poly1305`，而 SP4 在 x86-64/AArch64 上不编译。`aead_arm_selftest()` 也只查 aes/ctr_cbc/sm4/ghash。于是 `aead_ccp.c` 那句「`ops->poly1305` remains reachable for the one-shot Poly1305 API」是**不成立的断言**——没有任何路径经它算 Poly1305。

[下一步] 判「内核有测试」不能只看「它被登记进 ops 表」。必须再查一层：**表槽有没有调用方**。做法：`grep -rn -- '-><slot>' src/`，逐个确认调用点是否在目标架构的编译单元里（SP4/x86/arm 各是 `#if` 隔开的）。若只有自检读、而自检不查该槽，就等于零调用。补测时直接调 `ops-><slot>` 是最诚实的覆盖方式（不走公开 API，因为公开 API 可能根本不经过表），并配一个绝对向量防止「内核与便携实现同错」。

## [D-equivalent-mutation-overwritten-store] 在函数开头插 return 可能是等价变异

[尝试] 毒化 Poly1305 内核用「函数体开头 `if (len != 0u) { return; }`」。

[错误] GREEN，一开始误以为又是覆盖率问题。实际是内核末尾有 `aead_store_le32(tag + 0..12, ...)` 把 tag 全部重写，头部 return 之后的代码仍然执行了并写满输出——这个变异**行为等价**，改了等于没改。

[下一步] 选变异点必须落在**唯一决定输出的语句**上：最后写入结果的 store、决定分支的谓词、或语义常数（如 clamp 掩码）。判据是「这条语句改动后，若测试不红，则说明测试看不到该输出」，而不是「函数开头塞个 return 最省事」。验证方法：变异后看反汇编或用两个不同变异点交叉确认。

## [D-length-only-assertion] 断言了输出长度，就以为验证了输出

[尝试] 毒化 `aead_sha1_ce_blocks`（每块后翻转 state 一位），跑六个 digest 测试，期望至少一个变红。

[错误] 全 GREEN。反汇编确认变异确实进了目标代码（`eor w3, w3, #0x1` 就在 `aead_sha1_ce_blocks` 循环里），所以不是变异没应用。真正原因是两层叠加：①`aead_md_blocks()`（`digest_api.c:1145`）**只在 `buffered == 0 && len >= 64` 时**被调用，`digest_sha1_fips180` 的三条向量最长 56 字节，全走缓冲路径；②唯一够长的 `digest_million_a`（1 MB）对 SHA-1 只断言 `n == 20u`——**长度对了就通过**。一个只查长度的断言，等于什么都没查。

[下一步] 看到 `AEAD_CHECK(n == 20u)` 这类断言必须立刻问：这个分支的**内容**由谁验证？如果只有长度，就是零覆盖。补测要挑「能走到目标路径的最长输入」并校验完整摘要，期望值必须来自独立实现（本例用 Python hashlib），不能抄被测库自己的输出。查路径是否真被走到的方法：读分派函数的启用条件（这里是 `len >= d->block`），把测试输入按那个阈值排序。

## [D-test-file-never-compiled] 测试文件存在，但没有任何构建引用它

[尝试] 审 SVE2 覆盖时打开 `tests/arm/test_arm_sve2_chacha20.c`，发现 360 行、8 个用例、三个进程负控（`AEAD_SVE2_TEST_HIDE`），看起来是全项目最完备的 SVE2 验证。

[错误] 它**从未被编译过一次**。文件调用 `aead_chacha20_xor_arm()`，而该符号在当前树不存在（`grep -c` 在 `src/arm/chacha20_neon.c` 与 `src/arm/aead_arm_internal.h` 上都是 0），只活在 `.opencode/recovered/files/` 快照里。编译会失败，于是也没人注册它，于是失败永远不被发现——这是一种自我维持的沉默。`tests/arm/RECOVERED_TESTS.md` 其实记过「引用的 `aead_chacha20_xor_arm()` 已移除…直接注册会编译失败」，但档案归档案，没人据此扫全仓。

[下一步] 每个迭代周期必须跑一次「测试源文件 vs CMake 引用」的集合差：遍历 `tests/**/test_*.c`，检查文件名是否出现在任何 `CMakeLists.txt` 里。本轮脚本（`w746_scan.py`）扫描 95 个源文件、发现 6 个未引用：4 个是自带 `main` 的 bench/探针（合理豁免），2 个是真问题（`test_arm_sve2_chacha20.c` 编译不过、`test_arm_xts.c` 是 2 行 stub）。**「测试存在」和「测试运行」是两件事，只有集合差能分辨。**

## [D-comment-describes-nonexistent-implementation] 注释描述的分组结构，内核里不存在

[尝试] 读 `aead_arm_sve2_chacha20_group_bytes()` 的头注释：「One SVE block group in bytes: svcntw() * 64」，据此以为 ChaCha20 内核按 SVE 向量宽度分组处理。

[错误] 内核是纯标量：`awk 'NR>=136 && NR<=172' src/arm/sve2_kernels.c | grep -cE 'sv[a-z]+_|svcntw'` = **0**，它按 64 字节逐块调用 `chacha20_block_core()`，没有任何分组。`group_bytes()` 返回的 `svcntw()*64` 是 CPU 向量宽度，与内核的分组方式无关，而且库内**无人使用**该函数（只有测试打印它）。文件名带 `sve2`、函数名带 `group`，都不构成实现证据。

[下一步] 判断「函数是否真的按某结构处理」必须读函数体并数向量指令，不能读注释、不能读函数名。`grep -cE 'sv[a-z]+_'` 是便宜可靠的判据（0 = 标量）。同时：一个返回「组大小」却不被任何消费者使用的函数，其契约本身就是可疑的——先查调用方，再看它承诺什么。

## [D-tautological-assertion] 三元表达式把断言化简成了 `n == n`

[尝试] 审「只查返回码不查数据」的测试，认为 `AEAD_CHECK(n == (...))` 这种带比较的写法至少校验了长度。

[错误] `tests/digest/test_digest_dispatch.c` 里写的是：
`AEAD_CHECK(n == (aead_digest_out_bytes(alg) != 0u ? aead_digest_out_bytes(alg) : n));`
当 `out_bytes == 0` 时，右式就是 `n`，整个断言变成 `n == n`——**恒真**。而 `out_bytes == 0` 恰好是 SHAKE128/SHAKE256 两个 XOF，它们都需要按调用方给的 `out_cap` 决定输出长度，正是最需要校验的一类。这个写法看起来「有比较、有函数调用、有分支」，实际上对关键分支什么都没断言。

[下一步] 看到条件断言必须对**每个分支**分别展开检查：写出 `a == (c ? x : y)` 后，分别代入 `c=true` 与 `c=false` 化简，若任一分支化简成 `p == p` 之类恒真式，该分支就是零覆盖。本轮做法是把它拆成显式的 `if (want == 0u) { want = sizeof(out); }`，两个分支各有具体期望值。对照实验（旧断言 GREEN / 新断言 RED）是证明修复必要性的唯一硬证据，不能只声称「更严谨」。

## [D-invariant-documented-never-tested] 文档承诺的不变式，可以完全没人测

[尝试] 审 `aead_common.h` 顶部的 11 条设计不变式（I1..I10），逐条找对应测试。

[错误] **I2** 写得非常明确（`:13-14`「No pointer inside a public context; a context may be memcpy'd and used at the new address」，en/zh 文档各一份），但全仓只有两处真的搬移了上下文：`tests/soft/test_aria.c:642`（一个 key 上下文）和 digest 上下文。**四个流式上下文（GCM/CCM/EAX/OCB）从未被 memcpy 过**——而它们恰恰携带最多状态（缓冲的 AAD 尾部、待输出的 keystream、计数器、flags）。一个在 init 时把 `st` 存进全局、之后只用缓存的指针的缺陷，能让全部 6 个既有用例继续通过。

[下一步] 「文档里写了」不等于「有测试」。做法是把不变式逐条抄成检查项，对每条问两个问题：①哪个测试会因为它被破坏而变红？②那个测试有没有真的把上下文搬走/清零/跨线程用？答不上来就是零覆盖。补测时搬移要**把源对象清零**，否则残留在源对象里的数据会掩盖「用了旧地址」的缺陷。

## [D-update-need-not-emit-everything] update() 不保证输出全部输入

[尝试] 写 I2 搬移测试时，每次 `aead_any_stream_update(...)` 之后断言 `out_len == 输入长度`。

[错误] 7 个检查全红。原因是 GCM/CCM 会缓冲不满一块的尾部，`out_len` 可以小于输入——这是**正常契约**，不是缺陷。我把自己对「流式 API 应该立即吐出所有字节」的错误预期写成了断言。

[下一步] 流式 API 的断言只能落在**最终**输出上：累加每次 `out_len` 到 `written`，在 `final` 之后断言 `written == 总输入长度`，再比对最终密文与 tag。不要对中间某次调用的输出长度下断言，除非契约明确写了「每次 update 必须输出它消费的全部字节」。

## [D-invariant-scope-too-wide] 「任何地方都不分配」跨不过可选模块

[尝试] 审不变式 I1（`aead_common.h:10`「No allocation anywhere. Every context is a fixed published size.」），准备直接判它成立——核心代码看起来完全无分配。

[错误] 核心确实干净（八个目录、136 个文件零分配），但 `src/net` 有 13 处 `calloc/free`。那个目录由 `AEAD_BUILD_ASIO` 控制（默认 OFF），默认构建根本不编译它——于是**两件事同时成立**：默认库真的无分配，而「anywhere」这个措辞是假的。`aead_net_ctx.h` 是公开头文件，它用不透明句柄 + create/destroy，本来就不是「固定大小上下文」，I1 描述的对象根本不包含它。

[下一步] 审不变式先划清**它描述的是哪一层**：把所有实现目录列出来，逐目录查，而不是抽查核心几个。发现某个目录违反时，先问它是「缺陷」还是「不在该不变式的范围内」——本轮答案是后者，处理方式是收窄措辞（点名例外）而不是改实现。收窄之后必须补门禁，否则下一轮又会退化成口说无凭：`check-no-allocation.py` 用**显式短豁免表**（只有 `net`），新目录默认纳入扫描，这样「豁免」本身也要被审查。

## [D-invariant-without-gate] 写下不变式却没写门禁，等于没写

[尝试] 假设 I1 有某种自动守护（毕竟它在头文件里以「testable contract」列出，en/zh 各写一份）。

[错误] 全仓 **没有**任何测试或脚本检查分配调用（`grep -rln malloc scripts/` 为空，`grep -rn 'I1|no allocation' tests/` 只命中 `test_des.c` 里一句提到 I10 的注释）。也就是说这条不变式此前完全靠人工自觉。

[下一步] 每条声称「testable contract」的不变式都要有对应门禁或测试；没有就是文档在自我表扬。补门禁时必须同时给出：①正例（当前树 PASS）②反例（注入违规必须 RED）③对照（豁免目录里的违规必须仍然 PASS，证明豁免范围精确）。

## [D-gate-exists-but-not-in-gates] 脚本存在、能跑通，却不在门禁数组里

[尝试] 审「文档示例是否会被验证」，找到 `scripts/check-doc-snippets.sh`，单独运行：`compiled=11 run=0 failed=0` 全通过。

[错误] 它**不在 `scripts/check-doc-gates.sh` 的 `GATES` 数组里**。全仓只有 `scripts/build-all.sh:558` 一处调用它，那是独立 stage，不是日常门禁。也就是说日常跑 `check-doc-gates.sh` 时，11 个文档片段的编译状态完全未知——改了 API 却没改示例，日常检查不会红。

[下一步] 审「某类检查是否存在」不能只看脚本文件在不在，要看它**是否被门禁入口调用**。判法：`grep -rn '<脚本名>' scripts/check-doc-gates.sh`；不在数组里就是没接入。接入后必须补变异（改坏一个片段 → 门禁必须 RED），否则无法区分「接入了但从不失败」与「没接入」。

## [D-false-unverified-record] 把「编译期断言」误记成「未建测」

[尝试] 748 把 I3（ILP32/LP64/LLP64 尺寸一致）与 I8（一次性操作对 key 只读）都记进「未验证」清单。

[错误] 两条其实都有守护，只是形态不是 `tests/*.c`：I3 由 `src/modes/*.c` 里的 `AEAD_STATIC_ASSERT(sizeof(<layout>) == AEAD_*_BYTES, ...)` 与 `include/aead/aead.h:238-254` 的 16 条 C++ `static_assert` 保证，编译期无条件成立，比运行时测试更强；I8 有 `tests/aead/test_thread_safety.c` 用真 pthread + TSan。我按「有没有对应测试文件」去找，漏掉了「编译期断言」这种形态。

[下一步] 判某不变式是否被守护，要枚举**四种**形态：①运行时测试 ②编译期断言（`AEAD_STATIC_ASSERT` / `static_assert`）③门禁脚本 ④构建失败（如 `-Werror`）。只看 ① 会系统性低估覆盖率，并制造假「未验证项」——这已经是同类错误第二次出现（747 的 XOF 也是结论过窄）。

## [D-compile-only-gate] 门禁只编译不执行，等于只检查了拼写

[尝试] 750 把 `check-doc-snippets.sh` 接进门禁后，认为文档示例已被验证——因为该脚本跑出 `compiled=11 run=0 failed=0`。

[错误] `run=0` 不是因为「没有片段需要运行」，而是因为门禁**没传 `--run`**。脚本支持 `--run`（实测 `compiled=11 run=9 failed=0`，9 个带 `main()` 的片段确实执行），但 `check-doc-gates.sh` 统一用 `bash "scripts/$g"` 调用，参数传不进去。于是「示例编译通过、运行却返回非零」这类缺陷完全不可见。

[下一步] 接入一个带可选模式的检查脚本时，必须确认**门禁传了哪个模式**：`grep -n '<脚本名>' check-doc-gates.sh` 看调用行有没有参数。`run=0` 这种读数要追问「为什么是 0」——是没东西可跑，还是没让它跑。变异也要专门造「编译通过 + 运行失败」的形状（本例把 `if (st != AEAD_OK)` 反转），因为编译失败会被更早的分支抓住，证明不了运行阶段被检查。

## [D-tool-script-is-not-a-gate] 零引用脚本不等于缺口，要先分清工具与门禁

[尝试] 扫出 3 个「零引用脚本」（`audit-a-fixdiff.sh`、`audit-a-fixsetup.sh`、`oracle-selfcheck.sh`），第一反应是「都该接进门禁」。

[错误] 逐个看内容后结论相反：前两个硬编码 `/home/jay/audit-a-iso`、`.opencode/backups/perf-floor-gate-fix-20261025-120510` 这类一次性路径，是**历史审计取证脚本**，接进门禁会立刻失败；`oracle-selfcheck.sh` 验证的是 **oracle 工具自身**是否可靠（`FAIL=0`），而产品对 OpenSSL 的差分已由 3 个 ctest 覆盖，`oracle-diff.sh` 还需要 `--candidate` 参数、是通用工具。三者都是**按需工具**。

[下一步] 判零引用脚本是否为缺口，必须打开看三件事：①有没有硬编码的一次性路径 ②它验证的对象是产品还是工具本身 ③产品是否已被别处覆盖。三者任一成立就归类为「按需工具」，只在档案里记录，不强行接入。**「没被调用」是事实，「应该被调用」是判断，两者之间要读代码。**

## [D-gate-red-may-be-a-crash] 「门禁变红」必须先验红是谁判的

[尝试] 752 给 `check-doc-snippets.sh` 加超时，首版写成 `timeout "${RUN_TIMEOUT}" "${out}" >... 2>&1` 然后 `rc=$?`。脚本头是 `set -euo pipefail`。跑 F1（死循环片段）得到非零退出，我据此写下「门禁 RED 且被限时，已修复」。

[错误] 那个非零**不是门禁的判决**，是 `timeout` 返回 124 触发 `set -e` 把整个脚本打死，`rc=$?` 与后面所有 `RUN FAIL` 分支全是死代码。F3（`--run-timeout 2`，同一片段）预期 rc=1 实得 rc=124 才暴露：脚本自己崩了，不是它判了失败。两种情形在退出码上都非零，**不可区分**。

[下一步] 断言「门禁变红」必须同时检查输出里有没有门禁自己的判决行（本例 `RUN FAIL <name> timed out after Ns`、`RESULT: FAIL`）。只有退出码没有判决行，一律按「脚本自身崩溃」处理，不计为红证。写 `set -e` 下的命令必须用 `rc=0; cmd || rc=$?` 形式捕获非零，禁止 `cmd; rc=$?`。反证方式：另设一个**更小**的超时参数跑同一变异，崩溃型会再次给出 124，判决型会给出 1 + 判决行。

## [D-gate-checks-nothing] 门禁扫描集合为空时照样报 PASS

[尝试] 753 审「门禁是否有零项守卫」，扫 20 个门禁，全部没有。再查「当前是否已经在空跑」，发现 `check-doc-structs.py` 报 `RESULT: PASS -- 0 struct declaration(s)` 已经不是一天两天了。

[错误] 它用 `os.listdir(docs)` 扁平列举，只看到 `docs/README.en.md`（0 个 struct）；真实的 16 个 struct 全在 `docs/api/`。把 `aead_buf` 的 `len` 改名成 `length` 后门禁仍报 PASS——**它是彻底失效的，不是"覆盖不足"**。同类问题在 `check-doc-args.py`：注释写「walked recursively below」，代码是 `os.listdir`。

[下一步] 每个「扫描某类对象」的门禁都必须有零项守卫：扫描数为 0 即 FAIL，并在输出里打印实际扫描数。判一个门禁是否在工作，最低成本是看它打印的计数——`checked: 0` / `scanned 0 files` 一律视为失效。就算计数非 0 也要抽查：`check-doc-args.py` 修好范围后计数从 22 涨到 31，但其中对 `build-wsl.sh` 的检查全被 `accepts_unknown=True` 短路，**计数正常也可能全是空转**。

## [D-parse-shadowed-by-nested] 用非锚定正则抓 shell case 块，会连嵌套 case 一起吞掉

[尝试] `check-doc-args.py` 用 `re.search(r'case "\$1" in(.*?)\nesac', txt, re.S)` 取参数解析器。`build-wsl.sh` 里有 4 个 `esac`（`:59`/`:96`/`:101`/`:157`），只有 `:59` 是行首无缩进，于是非贪婪匹配一路吞到 `:157`。

[错误] 被吞进来的三个嵌套 `case "${MODE}" in` / `"${ARCH}" in` / `"${COMPILER}" in` 各有自己的 `*)` 分支，逐行解析时后一个覆盖前一个，最后 `accepts_unknown` 变成 `True`：`build-wsl.sh` 从此对任何参数都放行，门禁形同虚设。`perf-floor-gate.sh` 更隐蔽——它的第一个 `case "$1" in` 在 `valid_floor()` 辅助函数里（`:144`），真解析器在 `:168`。

[下一步] 抓 shell 块不能只看 `
esac`：必须以**同缩进**收尾（`^(<indent>)esac$`），并且优先选 `while [ "$#"` 循环之后的那个 `case "$1" in`。分支行匹配 `^([^)]+)\)(\s|$)`：`\s` 必须可省，因为 `--build-dir)` 这类分支模式独占一行。抓完必须打印解析结果自检（flags/位置字面量/accepts_unknown 各是多少），否则错了也看不出来。

## [D-regex-whitespace-crosses-lines] `\s` 在 `re.S` 下会吃掉换行，把下一条命令当成参数

[尝试] 文档里连续两行：
```
bash scripts/build-wsl.sh release native
bash scripts/check-cxx-matrix.sh
```
参数捕获组是 `((?:\s+[^\s#`]+)*)`。

[错误] `\s` 匹配换行符，于是第一个脚本的参数列表变成 `release native bash scripts/check-cxx-matrix.sh`。修好扫描范围后一次性炸出 238 个假 FAIL，全是这个形状。

[下一步] 抓「单行的命令行」必须把空白限定为 `[ \t]`，或用 `[^\n;|&<>`#]*` 明确排除换行与 shell 分隔符。判据：一个「参数列表」正则里出现裸 `\s` 就审查一遍，问它是否可能跨越行边界。

## [D-report-claims-not-in-code] 报告声称已修，代码里根本没有

[尝试] 753 发现 `check-doc-commands.py` 用扁平 `os.listdir`。去 `docs/reports/` 找历史记录，翻到 SP274 与 SP294 两份报告，各自详述了修复方法、自测项、变异 KILLED 结果、「17 个门禁全部 PASS」。

[错误] 核对代码后：`documented_files()` 仍是 `os.listdir(d)`，`known_targets()` 仍单返回集合，`:84` 仍是 `if targets and ...`（空集即静默跳过）。**两份报告描述的修复一行都不在 `scripts/` 里**，实现只存在于 `.opencode/recovered/files/`。同一模式在 `docgate_common.py` 上重复：SP303 声称三个门禁已改为 import，实测零个导入。

[下一步] 报告可以当作**线索**，绝不能当作**证据**。任何「某轮已修复」的说法，落地前必须 `grep` 到具体代码行（本例 `grep -n 'os.walk\|known_targets' scripts/check-doc-commands.py`）。报告里的「变异 KILLED」尤其不可信——它证明的是**当时那份代码**被杀，不证明当前代码含该修复。判据：报告 → 代码指纹（函数签名、关键字面量）→ 运行输出，三者都对上才算修复存在。

## [D-scope-shrink-is-silent] 扫描范围缩水不会让门禁变红

[尝试] 754 变异 M7：把共享 `documented_files()` 从 `os.walk`（332 文件）改回 `os.listdir`（6 文件），想看三个消费者是否报警。

[错误] **三个门禁全部仍 `PASS`**，只是计数悄悄下降：`check-doc-args` 31→8、`check-doc-values` 6→1。范围缩水在退出码上完全不可见。这正是 753 那两个缺陷能潜伏多轮的原因——「扫 0 个」和「扫全部」都打印 `RESULT: PASS`，只有数字不同，而没人读数字。

[下一步] 共享的「扫描集合」函数必须有**结构存在性守卫**：本例 `MIN_NESTED = 1`，统计非顶层文件数，低于阈值直接 `sys.exit`。这样 `os.walk` 退化成 `listdir`、或 docs 目录被移动，都会立刻失败而不是安静地少检查。推导：任何真实文档树都有子目录，所以「没有任何嵌套文件」必然是扫描失效。守卫的判据要选**结构性质**（有无嵌套）而不是**数量阈值**（`>= 300` 会在删文档时误报）。

## [D-crash-looks-like-red] 崩溃与守卫失败在退出码上不可区分

[尝试] 755 给 14 个门禁批量补零项守卫。守卫条件用了五个凭印象写下的变量名：`rows`、`decl_count`、`nstructs`、`table_count`、`compared`。

[错误] 五个变量**全都不存在**于对应脚本。门禁在真语料上直接 `NameError` 崩溃，退出码 1。而当轮我用的验收夹具只看「真语料 rc=0 / 空语料 rc≠0」——崩溃恰好让空语料那一侧给出非零，**看起来守卫生效了**。差一点就用一堆崩溃的门禁宣布「18/18 全部修好」。另有两处守卫插进 `main()` 却写成 0 缩进，`IndentationError`，同样是「崩溃冒充 RED」。

[下一步] 判「守卫是否生效」必须**两侧都对**：真语料 rc=0 **且** 输出含 `RESULT: PASS`；空语料 rc≠0 **且** 输出含新守卫的判决行（如 `zero ... scanned`）。只有退出码没有判决行，一律按崩溃处理。这与 [D-gate-red-may-be-a-crash] 是同一条规律第二次出现，区别是这次发生在我**新增**的代码上，而不是既有脚本。补守卫前必须先 `grep` 出真实的计数变量名，禁止凭印象命名。

## [D-guard-must-target-the-scan] 守卫要守「扫描是否工作」，不是「结果是否为空」

[尝试] 给 `check-doc-orphans.py` 补守卫时写 `if not orphans: FAIL`。

[错误] 这个门禁的正常正解就是**零孤儿**，守卫把正确状态判成故障。同理 `check-doc-macro-usage.py` 的正常正解是「零未使用公共宏」。正确的守卫对象是**被扫描的总体**：orphans 要守 `hdr`（头文件里扫到的宏总数），macro-usage 要守 `macro_defs()` 是否为空。

[下一步] 写零项守卫前先回答：这个脚本的「健康状态」是哪一个计数为 0？如果是结果集为 0，那就要守它的**输入集**。判据：守卫的条件变量必须是「扫描到了多少东西」，不是「其中有多少不合规」。

## [D-snapshot-overwrites-accumulator] 声明索引被 ORPHAN 快照整体覆盖

[尝试] 756 收尾跑 `w729_decl.py` 重新生成 process.md 的备份声明块。脚本逻辑：向 sp292 要当前 ORPHAN 列表 → 对每个孤儿算 sha256 → **用这批孤儿行拼出整块** → 定位 `BACKUP-DECLARATIONS-BEGIN/END` 后整体替换。

[错误] 输出 `declaration block replaced with 4 rows`，紧接着 `orphans=226 MANIFEST=DIRTY`。原因：ORPHAN 只报告**当前未声明**的备份，是一个差值快照；用它重建整块就等于把此前 226 行声明全部删掉。这正是第 18 条 D4「禁止快照覆盖累计数据」。更糟的是脚本**自己**在末尾调用 sp292，把 `orphans=226` 打印出来却仍以 rc=0 退出——失败是可见的，只是没有被当作失败。

[下一步] 声明索引是**累计集合**：`rows = parse_rows(existing)` 再 `rows.update(new_orphans)`，禁止 `rows = new_orphans`。已按此改写 `w729_decl.py`（kept=230 added=2 total=232），并做探针验证（临时造一个备份文件 → 跑脚本 → 期望合并而非覆盖 → 删除探针 → 复核 `orphans=0`）。判据：任何「重新生成索引/清单」的脚本，先问「源数据是全量还是增量」，源数据是增量就必须 merge。

## [D-permutation-spreadsheet-must-match-input] 夹具的 allowed 清单必须来自代码输入映射

[尝试] `w756_sanity.py` 按「删除哪个语料 → 哪些门禁允许 PASS」做断言，allowed 集合是我按门禁名手写的。

[错误] 首轮报 3 个违规，其中 `check-doc-enum-comments.py` **不是缺陷**——该门禁 `grep -c docs` = 0，只读 `include/aead`。我按「名字带 doc」推断它读 docs，错了。修掉这一条后剩 2 个，都是真缺陷。

[下一步] 夹具的允许集合必须由**代码里实际出现的路径常量**推导（`grep -nE "ROOT,\s*'(docs|include|src)'"`），不能按名字猜。判据：任何「X 应该读 Y」的断言，先 grep 出 X 里的路径常量再下笔。

## [D-conclusion-before-evidence] 两次先下结论后取证

[尝试] 756 写 process.md 时，对「两个门禁在 docs 缺失时仍 PASS」先写成「判定方向反了」，随后又改成「docs 覆盖是死代码」，两次都直接落盘。

[错误] 两次描述都不准确或未经取证：真实情况是 473 个声明**全部有头注释**，所以「无头注释时才查 docs」这条分支从未执行——docs 侧确实是死分支，但没有任何「方向反了」的成分。此后又误以为文档缺 16 个函数，实测 `docs/api/aead_aead.en.md:546` 有 `*_stream_aad` 小节以 `/* same shape: ... */` 覆盖，文档是完整的。

[下一步] 结论必须写在证据之后。本项目已多次出现「报告先于取证」，判据：任何形如「它其实是……」的句子，必须先有一条 `[READ:]`/`[BASH:]` 支撑，否则只能标注「未验证」。


## [D-fixture-creates-empty-input] 夹具造空目录，掩盖了被测门禁的真实判决

[尝试] 756 的 `w756_sanity.py` 用 `build(keep)` 造部分清空语料，对 `scripts/` 分支只执行 `os.makedirs(dst)`，不复制任何脚本，然后断言 args/values/commands 三个读 `scripts/` 的门禁的判决。

[错误] 这三个门禁在**每个**场景都因为「`scripts/check-doc-*.sh` 不存在」而失败，与「被删掉的语料」毫无关系。它们三者的断言于是从未真正执行——夹具通过，但通过的理由是错的。同类错误还有：`build/` 不参与夹具，导致 `check-doc-commands.py` 因 `build.ninja` 缺失而在三个场景全都 FAIL。

[下一步] 夹具的每个输入目录都必须按真实内容构造（复制或 symlink），并显式记录「这个目录是否参与被测判定」。判据：夹具里出现 `os.makedirs` 而后续不写入任何文件的目录，就是可疑的空输入，必须让它要么被完整填充，要么从被测集合中排除。

## [D-isdir-accepts-empty-dir] isdir 守卫放过「存在但为空」的目录

[尝试] 756 给 12 个门禁补了 `if not os.path.isdir(HDR): FAIL` 形式的守卫，测了「目录删除」与「目录存在」两种情况。

[错误] `os.path.isdir` 对空目录同样返回 True。实测 `src/` 存在但为空时 `check-doc-macro-usage.py` 仍 `rc=0 PASS`，扫描了 573 个文件却一个源码都没看到——扫描范围归零而判决是绿的。截断的 checkout 正是这种形态（目录树存在、文件缺失）。

[下一步] 守卫必须检验「这个根目录贡献了多少个文件」而不是「路径是否存在」。可用形态有两种：扫描后统计 `covered` 集合（本轮采用），或在进入扫描前检查目录非空。判据：任何 `os.path.isdir` 守卫，问一句「空目录会让它通过吗」，会就换成内容计数。

## [D-required-roots-must-match-walk-scope] 必需根目录清单必须与实际扫描范围一致

[尝试] 给 `check-doc-macro-usage.py` 加「必需根目录必须贡献文件」守卫时，我把 `include` 和 `bench` 也列进去。

[错误] 两个都是误伤：`include/` 根本不在 `all_text()` 的 walk 范围（它只走 `SOURCE_DIRS + ['docs','scripts']`，头文件通过 `HDR` 单独读取）；`bench/` 在本仓库是空目录（`git ls-files bench` 为空、`ls bench` 为空）。两次改动都让真语料 `rc=1`。

[下一步] 「必须存在」的清单必须从「实际被扫描的清单」派生，不能从「仓库里看起来重要的目录」派生。判据：写任何 `required = [...]` 之前，先 grep 出遍历循环的输入表达式，逐项对上。


## [D-shell-gates-not-in-corpus-tests] Python 门禁测完了，shell 门禁漏在外面

[尝试] 755/756/757 连续三轮给「空语料」建档，每轮都按 `*.py` 枚举门禁，测了 18 个。

[错误] `scripts/check-doc-gates.sh:13-33` 的数组里共 20 项，另两个是 shell 脚本。`check-doc-snippets.sh` 在空 `docs/snippets/` 下打印 `compiled=0 run=0 failed=0` 然后 **rc=0**——纯绿灯、零检查，和 755 抓到的 14 个 Python 门禁是同一类缺陷，只是语言不同所以被枚举方式漏掉了。

[下一步] 枚举被测对象必须以其**注册清单**为准（此处是 `check-doc-gates.sh` 的 `GATES=` 数组），不能以「我惯用的文件后缀」为准。判据：任何「全部 N 个 X 都测过了」的结论，先 grep 出 X 的权威列表并逐项点名，数量对不上就是漏了。

## [D-bash-glob-fakes-a-red] 空目录下未展开的 glob 会伪造 RED

[尝试] 观察 `check-header-self-containment.sh` 在空 `include/aead/` 下的行为，看到 `rc=1` 就准备判为「守卫已生效」。

[错误] 该脚本用 `for h in include/aead/*.h` 遍历。空目录时 bash 不展开 glob，循环体执行一次、`h` 就是字面量 `include/aead/*.h`，于是 `total=1`、三次编译全部因「文件不存在」而失败，最终 `headers: 1, failing: 3` + `rc=1`。判据（`total==0`）从未触发，`rc=1` 是编译崩溃的副产物。这是「崩溃冒充 RED」的第五次出现，这次是 bash 而非 Python。

[下一步] bash 里任何 `for f in dir/*.ext` 都必须配 `shopt -s nullglob`（或显式 `[ -e "$f" ] || continue`），再用独立的计数变量做零项判定。判据：看到 `rc!=0` 先找 `RESULT:` 行；找不到判决行就是崩溃。


## [D-verdict-line-missing-on-failure] 判据只在成功侧存在

[尝试] 755-758 四轮都用「输出含 `RESULT:` 行」来区分「门禁判定」与「门禁崩溃」。759 抽查 20 个门禁在空语料下的失败输出，本以为三行 `FAIL+RESULT` 就够。

[错误] `check-doc-args.py` / `check-doc-values.py` / `check-doc-commands.py` 失败时 **stdout 一个字都没有**。根因在共享的 `docgate_common.documented_files()`：守卫写成 `sys.exit('...')`，而 `sys.exit(str)` 把消息写到 **stderr**。三个门禁的失败在只看 stdout 的检测器里和崩溃完全无法区分——我前四轮用来判定的那把尺子，对这 15% 的门禁是失明的。

[下一步] 判据必须**两侧都验证**：既检查 PASS 时是否打印 `RESULT: PASS`，也检查 FAIL 时是否打印 `RESULT: FAIL`。判据：任何「用某字符串是否存在来区分两种状态」的检测，必须造出两种状态各跑一次，确认该字符串在两种状态下都有定义（且可区分）。

## [D-fixture-missing-shared-module-again] 夹具漏拷共享模块，第三次同型

[尝试] 759 的 `w759_bothdir.py` 把每个门禁复制到空夹具里跑，ROOT 改指向夹具。

[错误] args/values/commands 三个门禁在文件头 `sys.path.insert(0, dirname(__file__))` 后 `from docgate_common import documented_files`。夹具里没有这个模块，三者全部 `ModuleNotFoundError` 崩溃，被我的脚本归类为「NO RESULT LINE」——看起来正好像 759 要证明的那个缺陷。补上 `docgate_common.py` 后三者正常输出判决行。

[下一步] 夹具必须复制**被测对象的全部运行期依赖**，不只是被测文件。已知的第三次同型：①757 夹具只建空 `scripts/` 不拷脚本；②757 夹具不含 `build/` 导致 `check-doc-commands` 全场景失败；③本轮漏拷共享模块。判据：夹具跑出的 red 必须先手工看一遍原始 stderr，`ModuleNotFoundError` / `FileNotFoundError` 是夹具缺陷信号，不是被测缺陷。


## [D-stale-build-tree-is-silent] 过期构建树不会让任何门禁变红

[尝试] 760 审计「构建产物新鲜度」，此前多轮把 `build/wsl-release-native freshness` 标为未验证。

[错误] 该目录的对象文件停在 11-30 03:38，而源码更新到 12-01 12:57——旧 20 小时。但 `check-doc-snippets.sh` 拿它跑完整门禁仍 `rc=0 PASS`，两份归档（新鲜 vs 过期）判决完全一致（11 编译 / 9 运行）。符号也完整（473/473）。**结论：这条「未验证」项的真实风险远低于账面**——不是「可能全绿是假的」，而是「全绿是真的，只是验证的是旧库与旧库行为一致的子集」。

[下一步] 审计「构建新鲜度」要先分清两件事：①产物是否与源码同步；②不同步是否改变判定。本轮分别测了两者（前者 STALE、后者判决相同）。判据：不要看到 mtime 陈旧就假设结论失效，必须做**对照实验**（同一组用例分别对新鲜/过期产物跑一遍）才能判定影响。

## [D-warning-invisible-to-tail] 只看输出尾部会看不到前置警告

[尝试] 给 `check-doc-snippets.sh` 加了过期库警告，验证时用 `out=$(cmd 2>&1); echo "$out" | tail -6`。

[错误] 警告打在脚本很靠前的位置，`tail -6` 只剩末尾的 COMPILE 行，我一度判定「守卫没生效」。改用 `grep -c 'warning:'` 得到 3，确认存在。这是「只看尾部」同型错误的又一次（前有 `cmd | tail; echo rc=$?` 取错退出码）。

[下一步] 验证「某输出是否存在」必须用 `grep -c`/`grep -q` 精确探测，禁止用 `tail`/`head` 抽样代替。判据：只要问题是「有没有」，就不能用只保留部分输出的命令。


## [D-cmakecache-is-not-a-build-timestamp] CMakeCache.txt 不代表构建新鲜度

[尝试] 给 `perf-floor-gate.sh` 加陈旧检测，判据用 `find src include -newer "$BUILD/CMakeCache.txt"`——直觉上「缓存比源码旧就说明该重配」。

[错误] 新鲜的 `build/` 树也报了 3 条警告。实测：`build/CMakeCache.txt` = **11-22 06:26**（只在 cmake configure 时改写），`build/libaead.a` = **12-01 12:59**，源码 = **12-01 12:57**。缓存比产物老 9 天，任何「缓存 vs 源码」的比较都会误报。

[下一步] 判断构建树是否陈旧，基准必须取**产物**（`.o`/`.obj`/静态库）的最新 mtime，不能取配置文件。判据：`CMakeCache.txt`、`build.ninja`、`compile_commands.json` 都是 configure 的产物，它们的 mtime 反映「上次配置时间」，不反映「上次编译时间」。

## [D-backup-without-hash-check] 备份前不比对已有备份，制造重复条目

[尝试] 761 改 `perf-floor-gate.sh` 前按惯例备份为 `perf-floor-gate.sh.20261201-223000.pre-w761`。

[错误] sp292 报 `duplicates=1 MANIFEST=DIRTY`：新备份与 `perf-floor-gate.sh.20261123-134334.floor2-w587` **sha256 完全相同**（`a52d4f12…`，59898 字节）——该文件自 11-23 起一个字节都没变。白占一份备份，还让 MANIFEST 变脏。

[下一步] 备份前先 `sha256sum` 目标文件，并在备份目录里查同名文件的历史 sha256；命中则跳过备份（内容相同，旧备份已足够）。判据：备份的价值在「能回滚到某个内容」，不在「有 N 个文件名」，内容相同的第二份是噪声。


## [D-line-oriented-grep-misses-wrapped-decls] 行导向的正则漏掉跨行声明

[尝试] `check-missing.sh` 要列出「头文件里声明了但库里没定义」的函数，用 `grep -oE 'AEAD_API[^(]*\b(aead_[a-z0-9_]+)\('` 逐文件提取声明名。

[错误] 该正则按行匹配，跨行书写（`AEAD_API aead_status` 换行后才是 `name(`）的声明一条也提取不到。夹具实测：文件中同时放单行与跨行声明，原正则只返回单行那个。对审计工具而言，**少报比多报危险**——它会把「声明了但没实现」的缺陷藏起来。

[下一步] 解析 C 声明必须先归一化换行（`re.sub(r'\n\s*', ' ', text)` 并处理 `\<newline>` 续行）再做匹配，不能逐行 grep。判据：任何「从源码里抽取结构」的正则，先问「如果它跨行写还会匹配吗」。

## [D-invented-symbol-in-test-fixture] 在测试夹具里凭印象编造符号名

[尝试] 给 `check-missing.sh` 做变异测试的对照组 M3：放一个**真实存在**的符号，断言脚本应当 PASS。

[错误] 我写了 `aead_aes256_gcm_encrypt`，运行得到 FAIL，我一度以为对照组设计失败。`nm -g --defined-only build/libaead.a | grep gcm` 显示真实名字是 `aead_gcm_any_aad` / `aead_gcm_any_clear` / …，**`aead_aes256_gcm_encrypt` 从来不存在**，是我编的。改用实测存在的 `aead_any_stream_aad` 后 PASS。

[下一步] 夹具里出现的任何符号名都必须先用 `nm`/`grep` 核实存在性再写入——这是 755「五个变量名全不存在」的同一类错误（凭印象造标识符）。判据：写进测试的标识符，必须能指到它的定义处。

## [D-fixed-tmp-path-in-audit-tool] 审计脚本写死 /tmp 共用文件名

[尝试] 阅读 `check-missing.sh` 原始实现，它把中间结果写到 `/tmp/defined.txt` 和 `/tmp/missing.txt`。

[错误] 同一台机器上并发跑两个实例（或不同仓库各跑一次）会互相覆盖中间结果，输出可能混入另一个仓库的符号集，而脚本仍报 `missing count: N`。这种污染是静默的，退出码不会变红。

[下一步] 脚本内所有临时文件都走 `mktemp -d` + `trap 'rm -rf "$TMP"' EXIT`。判据：固定路径的中间文件 = 并发不安全 + 可残留；凡是「先写临时文件再比较」的脚本都要检查这一点。


## [D-fixture-needs-the-full-runtime-tree] 夹具必须镜像运行期依赖的全部目录

[尝试] 763 验证 `check-doc-gates.sh` 的退出码传播。夹具复制了 `scripts/`、`docs/`、`include/`、`src/`、`tests/`、`bench/`，然后跑基线，期望 `RESULT: PASS`。

[错误] 基线返回 `RESULT: FAIL -- at least one gate failed`。原因：漏了 `build/`。`check-doc-commands.py` 需要 `build/wsl-release-native/build.ninja` 解析 `--target`，`check-doc-snippets.sh` 需要 `build/wsl-release-native/libaead.a` 链接文档示例。两者在夹具里找不到输入，于是失败——与被测的运行器毫无关系。我一度准备把它读成「运行器有缺陷」。

[下一步] 夹具必须镜像**被调用链读取的所有路径**，不只是「看起来相关的源码目录」。611/757/759/763 已四次同型（空 `scripts/`、缺 `build/`、漏共享模块、缺 `build` 镜像）。判据：夹具基线必须先跑到全绿，跑不绿就先查夹具缺什么，禁止把基线红当成被测缺陷证据。


## [D-fail-message-without-counter] 失败消息必须伴随失败计数

[尝试] 764 审计 `aead-mutation.sh` 的退出码语义。这份脚本有好几类失败输出：`MUTATION-SETUP-FAILED`、`NOT DETECTED`、`STILL RED`、`no mutations ran`。

[错误] 没有发现缺陷——但值得记录的是**检查方法**：只看「脚本有没有打印 FAIL 字样」是不够的，因为打印了 FAIL 却不增加计数器、最终仍 `exit 0` 的脚本比比皆是。正确的判据是「每条失败消息之后必须有 `fails=$((fails + 1))` 或 `exit 1`」。

[下一步] 审计任何带聚合计数的脚本，都要做这项静态检查：把失败消息行与其后的计数器自增行配对。本轮实现（`w764_mutation_audit.sh`）用「失败消息后 8 行窗口内找 `fails++`」的方式扫描，0 处缺失。判据：`echo FAIL` 不等于失败；只有计数器/退出码才算。

## [D-mutation-must-prove-it-changed-something] 变异守卫必须证明「确实改了东西」

[尝试] 阅读 `aead-mutation.sh` 的 `mutate()`，看它如何防止「改坏实现」这一步本身失效。

[错误] 这里没有缺陷，反而是一个值得推广的正确做法：内嵌的 Python 守卫在写回前检查 `if out == s: exit 2`——变异表达式没有实际改变文件时立刻判 `MUTATION-SETUP-FAILED`。没有这道守卫，一个写歪的 `replace()` 会让「变异后的实现」与原文相同，测试当然仍然通过，于是被误报成「红证缺失」（其实什么都没测）。

[下一步] 任何自动化变异工具都必须在写回前验证内容已改变。判据：变异的成功标准是「diff 非空」，不是「命令返回 0」。同一脚本里还有一条注释明确说某处「改成 `blocks - 1` 是语义等价的，任何正确测试都无法区分，所以不那样变异」——对假变异的自觉是这类工具可信的前提。


## [D-modified-file-is-not-mutation-residue] 「文件被改」不等于「变异没恢复」

[尝试] 765 实跑完两套变异脚本后，用 `git status --porcelain src/` 检查恢复情况，看到 44 个改动文件、其中 `src/aead/aead_gcm.c` 正是 `gcm-sm4-fused-guard` 变异的编辑对象，准备判定「恢复失败」。

[错误] 打开 `git diff` 后，该文件的改动是 **256→512 的注释与常量修正**（`const size_t fused_group = 512u;` 及其说明），与变异模式（删掉 `!is_sm4` 守卫）完全无关。这是工作树里既有的未提交内容。真正的判据是：变异特征串在 diff 中出现次数为 0、变异锚点在文件中仍然唯一。

[下一步] 审计「临时修改是否已回滚」必须比对**具体改动的特征**，不能只看 `git status` 是否显示 modified。判据：对每个变异，列出它引入/删除的确切字符串，检查这些字符串在最终文件里是否处于原始状态；文件整体是否 dirty 是无关信号（工作树本来就可能有其他未提交改动）。


## [D-cleaning-by-age-deleted-live-tools] 按时间清理删掉了仍在使用的验证器

[尝试] 766 用户要求清理本地垃圾。方案是「`.opencode/tmp` 里 3 天前的中间档删除」，用一个 KEEPLIST 保护当前每轮在用的 10 个脚本，其余按 mtime 一律删除（11613 个文件 / 411 MB）。

[错误] 清理后跑 `w699_gates.sh`，**sp302 报 `can't open file '.opencode/tmp/sp302/mem_hash_anchor.py'`**——我把它当成「3 天前的中间档」删了，实际它是**长期验证器**。连带 `sp287_check.py`（sp302 的依赖）也丢了。我的 KEEPLIST 只列了 10 个 `w7xx_*.sh|py`，完全没覆盖 `sp292/`、`sp302/`、`sp287/` 这类按 SP 编号组织的目录。

[下一步] `.opencode/tmp` 里同时存在**一次性中间档**和**长期工具**，按 mtime 清理必须先建立「长期工具清单」而不是「一次性清单」。判据：清理的保留规则应当基于「被哪些脚本引用」（反向依赖查询），而不是基于文件名白名单——本轮只要先 `grep -rl 'sp302\|sp287' .opencode/tmp/*.sh` 就能发现它们是活依赖。**恢复方法**：`backups/` 里有 `sp287_check.py.*.post-sp319` 与 `mem_hash_anchor.py.*.post-sp320`，恢复后 sp302 立即 GREEN。

## [D-cleanup-must-verify-after] 破坏性操作后必须立即跑全套验证

[尝试] 766 清理完先跑了 20 doc gates 与 ctest，两者都 PASS，我几乎据此宣布完成。

[错误] 那两项**不覆盖** sp292/sp302 校验器——它们在 `w699_gates.sh` 里。直到单独跑 `w699_gates.sh` 才暴露 sp302 文件缺失。如果只跑前两项就收工，会留下一个「看起来干净、实际被破坏」的工作树。

[下一步] 删除类操作的验证必须覆盖**所有依赖本地产物的检查**，尤其是：①引用 `.opencode/tmp` 的验证器（`w699_gates.sh`）；②引用 `build/` 的构建/门禁（`w738_build.sh`、`w740_final.sh`）。判据：清理名单涉及哪个目录，就要跑所有读该目录的检查，不能只跑「最常跑的那两项」。


## [D-prefix-match-makes-everything-look-referenced] 前缀匹配让所有树都显示"被引用"

[尝试] 767 给 45 棵构建树分类（ACTIVE / DOC-only / UNREFERENCED），用 `grep -F "build/$base"` 统计引用数。

[错误] **每一棵树都显示 ACTIVE**。原因：`build/wsl-release-native` 是 `build/wsl-release-native-clang`、`build/wsl-release-native-shipped` 的前缀，`grep -F` 把它们全都算上；同理 `build/wsl-gcc` 前缀匹配 `build/wsl-gcc-xxx`。前缀匹配对「目录名」这种有层级语义的字符串完全不适用。

[下一步] 路径类字符串必须用**边界正则**：`build/${base}([^A-Za-z0-9_.-]|$)`。改后真实分布才显现（有多棵树的引用数从 19 降到 1~3）。判据：凡是用 `grep -F`/`grep -q` 匹配「目录名或变量名」的场合，先问「它会不会是别名的前缀」。

## [D-32bit-only-compile-errors] 32 位平台的测试编译错误在 64 位上永远看不见

[尝试] 767 重建 `build/arm32-check` 与 `build/i686-check`，两者都 `build FAILED rc=2`。

[错误] 4 个错误，全是 32 位特有：①`test_aead_any.c` 传 `0x100000000ull` 给接受 `size_t` 的参数，32 位 `size_t` 下转换即溢出（`-Werror=overflow`）；②`test_aead_ccp.c` 与 `test_aead_gcm.c` 把 `aead_*_stream s;` 声明在 `#if SIZE_MAX > 0xFFFFFFFFu` 块**外面**，32 位下该块被编译掉，变量未使用（`-Werror=unused-variable`）。这两类在 64 位构建里恒为绿。

[下一步] 跨位宽代码的守卫必须同时覆盖**断言**与**变量声明**——只守卫语句、不守卫声明，就会在窄位宽上留下 unused 变量。判据：写了 `#if SIZE_MAX > ...` 之后，检查该块内是否用到了块外声明的变量；有则把声明一并移入。已验证的修法：声明移入守卫内 + `#if` 包裹超范围断言，变异测试 M1/M2 分别产生 2 个与 1 个错误。

## [D-stale-cache-blamed-on-toolchain] 陈旧缓存被误判为工具链环境限制

[尝试] 767 重建 `build/riscv64-check` 失败，报 `unrecognized opcode 'aes64esm'`, extension `zkne` required。当时检查发现 `build/sp4-riscv64` 的 `CMAKE_C_FLAGS=-march=rv64imafdc_zkn_zknd` 而 `riscv64-check` 为空，于是判定「工具链缺扩展，环境限制，非代码缺陷」。

[错误] 769 直接对已有缓存跑 `cmake --build` 仍失败，但 `rm -rf build/riscv64-check` 后重建**立即成功**，flags 正确继承为 `-march=rv64imafdc_zkn_zknd`。真因是 **CMake 的 `CMAKE_C_FLAGS_INIT` 只在缓存首次生成时生效**：`cmake/toolchain-riscv64-linux-gnu.cmake` 后来才加上 `set(CMAKE_C_FLAGS_INIT ...)`，而该树的 `CMakeCache.txt` 是加之前生成的。

[下一步] 判据：toolchain 文件里有 `CMAKE_C_FLAGS_INIT`/`CMAKE_CXX_FLAGS_INIT` 但树缓存的 `CMAKE_C_FLAGS` 为空 → **陈旧缓存**，不是环境缺陷。`rm -rf <tree>` 后重建即可，不要先归因到工具链。同类：`rebuild-known-trees.sh` 不清理缓存，任何 toolchain 的 INIT 变更都不会传播到既有树。

## [D-two-branch-semantics-drift] 同一函数两个分支对同一输入给出不同错误码

[尝试] 769 重建 `riscv64-check` 后 `soft_core` 测试失败：`test_core_utils.c:994` 期望 `AEAD_ERR_NOT_SUPPORTED`(-6)，实得 `0xfffffff9`(-7 `BACKEND_UNAVAILABLE`)。同型在 `sp4-ppc64le` 也出现。但 `sp4-riscv64`（旧产物）一直绿。

[错误] `src/core/aead_core.c` 的 `aead_backend_selftest()` 里，SP4 分支（RISC-V/PPC64LE/S390X/MIPS64/LOONGARCH 五个 id 共用一个 case 块）先查 `aead_backend_available()`，而 `default` 分支（同轮刚加的 19 行）先查 `aead_backend_compiled()`。一次构建只定义一个 `AEAD_ARCH_*`，其余 4 个 SP4 id 是「未编译」，`available()` 对它们返回 false → 得到 `UNAVAILABLE`；测试按 `compiled()` 判据期望 `NOT_SUPPORTED`。

[下一步] 修复：SP4 分支与 `default` 分支采用同一顺序（`compiled` → `NOT_SUPPORTED`，再 `available` → `UNAVAILABLE`）。**教训**：给一个分支修语义时，必须检查同一 `switch` 里是否有并列分支处理同一类输入；`default` 与「列举多个 id 的非 default 分支」尤其容易漂移。判据：把每个分支当作同一函数的部分定义，任何一对 (分支, 输入) 都应给出同一错误码。
**为何长期没暴露**：旧构建产物（缺陷引入前编译）一直绿，只有用最新源码新建的树才红。旧的「重建后跑测试」流程因构建失败跳过了测试，掩盖了缺陷。

## [D-find-exec-plus-wrong] find -exec + 对多文件产生错误结果

[尝试] 769 用 `find "$tree" -name CTestTestfile.cmake -exec grep -hoE 'add_test\([A-Za-z0-9_]+' {} + | ...` 统计注册测试数。

[错误] 对 `w534-*` 三棵树返回 `registered=0`，而 `ctest -N` 明确报 73 个测试。同一命令对 `build-deliver-aarch64` 却正常。`-exec ... +` 把多个文件合并成一次调用，`grep -h` 的输出行为与被测文件数、大小相关，结果不稳定。

[下一步] 统计 CMake 生成的 CTest 注册表时，直接 `cd <tree> && ctest -N` 让 CTest 自己报数，不要用文本扫描复现。文本扫描只在 `ctest` 不可用时作为兜底，且必须校验「注册数 > 0」否则报错而非静默返回 0。

## [D-ctest-r-rewrites-log] ctest 任何调用都会重写 LastTest.log

[尝试] 769 在 `w534-seedonly-aarch64` 跑 `ctest -R '^aead_gcm|...'` 三个测试做可行性试点。

[错误] 该树原本 80 条记录的 `LastTest.log` 被缩成 6 条，一度以为制造了覆盖回归。门禁 `check-tree-coverage.sh` 第 551 轮已记录「ctest REWRITES LastTest.log on every invocation -- including `ctest -N`」，但我没把这条记忆用在操作上。

[下一步] 判据：`LastTest.log` 是**最后一次调用**的快照，`CTestCostData.txt` 才是**累计**见证。单跑子集前先备份 Log，或干脆接受它的快照语义（门禁判据是 `log ∪ CostData`，CostData 累计，所以跑子集反而能补齐见证）。禁止在需要「完整运行证据」的场景下只跑子集。

## [D-gate-never-compared-witness-to-binaries] 门禁只看「有没有见证」，不看「见证是否对应当前二进制」

[尝试] 769 把 `check-tree-coverage` 的 GAP 从 10 清零并报完成。770 逐树比较 `libaead.a` 与 `LastTest.log` 的 mtime，发现 **25/27 棵树 STALE**：产物重建于 12-03，测试见证仍停在 11-24。

[错误] `scripts/check-tree-coverage.sh:765-783` 只检查「`libaead.a` 是否比源码旧」。重建会让 lib 变新，该条件从此恒假，门禁再不追问「跑过的新二进制吗」。受控实验证明判据是**缺失**而非宽松：`wsl-o0-constant-time` 产物比见证新 8 天仍报 `OK`；把 lib 推到未来（差距 9 天），**仍报 `OK`**。

[下一步] 已在源码新鲜度检查后追加「见证新鲜度」：取 `LastTest.log` 与 `CTestCostData.txt` 较晚者为 `wit`，`tests/` 下最新可执行文件为 `newest_bin`，`wit < newest_bin` 即 GAP。变异（`w770_mut.sh`）`23 gaps → 0（禁用）→ 22（恢复）`，判据是活代码。判据：凡「重建后仍报 OK」的门禁，都必须检查它是否比较了产物与见证的时序，而不是只看见证存在。

## [D-i686-ran-under-qemu-unnecessarily] 同架构宿主仍套模拟器，把 326 秒的正确运行拖成超时

[尝试] 770 重跑 `build/i686-check`，`pubkey` 报 `***Timeout 1200.02 sec`，停在 `pubkey_dsa_sign_verify`。

[错误] `cmake/toolchain-i686-linux-gnu.cmake` 末尾**硬编码** `CMAKE_CROSSCOMPILING_EMULATOR="qemu-i386"`。本机是 x86-64 且 `/lib/ld-linux.so.2` 在位，32 位 ELF **可原生运行**。同一个 `test_pubkey`：原生 **326 s / rc=0 / 31-31 全通过**，qemu 下超 1200 s。约 4 倍差距，且超时掩盖了真实结果（看起来像缺陷，实际测试是好的）。

[下一步] toolchain 内加运行时探测（写真实 `int main(void){return 0;}`、编译、执行），成功则不设 emulator 让 `tests/CMakeLists.txt:68` 的非交叉分支接管，失败回退 `qemu-i386`。变异（`w770_mut2.sh`）验证回退路径是活代码。判据：**跨架构 toolchain 的 emulator 不能硬编码**，必须先问「宿主能否原生运行该目标 ABI」。唯一例外是 ABI 与宿主相同的情形（x86-64 宿主上的 i686），其余异架构（aarch64/arm32/loongarch/mips64/ppc64le/riscv64/s390x）仍然必须模拟。

## [D-probe-with-empty-stdin] 探测程序用空 stdin 编译，链接失败被当成「宿主不支持」

[尝试] 770 首版 i686 原生探测：`execute_process(COMMAND gcc -march=i686 -m32 -x c -o probe - INPUT_FILE /dev/null)`。

[错误] 编译出的目标没有 `main()`，`ld` 报 `undefined reference to 'main'`，`_i686_cc_rc` 非零 → `AEAD_I686_NATIVE=FALSE`，修复完全不生效。而手工用真实 `main()` 编译运行 `rc=0`，证明宿主完全支持。

[下一步] 探测程序必须自己写源文件（`file(WRITE ... "int main(void){return 0;}\n")`），不能用空 stdin。判据：任何「编译+运行探测」都必须给被探测程序一个完整的、能成功链接的最小实现；把编译失败等同于能力缺失会得到系统性假阴性。

## [D-buildcache-keeps-emulator] CMAKE_CROSSCOMPILING_EMULATOR 是 CACHE，改 toolchain 不生效

[尝试] 770 改完 `toolchain-i686-linux-gnu.cmake` 后直接 `rebuild-known-trees.sh --only build/i686-check`，探测仍报 `AEAD_I686_NATIVE=FALSE`，且 `CMAKE_CROSSCOMPILING_EMULATOR:STRING=qemu-i386` 还在缓存里。

[错误] `set(... CACHE STRING ...)` 只在缓存无该键时写入；已存在的值不会被新版 toolchain 覆盖。`rebuild-known-trees.sh` 本身不清理缓存（769 已记录 `CMAKE_C_FLAGS_INIT` 同源问题）。

[下一步] 改任何 `CACHE` 变量后必须 `rm -rf <tree>` 再重建。判据：toolchain 里 `set(... CACHE ...)` 的参数变更，与 `*_FLAGS_INIT` 一样，都只对**新缓存**生效。
