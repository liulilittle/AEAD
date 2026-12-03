# plan.md [w628 压缩版] 全文=plan.md.20261125-060000.pre-w628 sha256=82cb1a6b355871cce0b2e5cf72ec75b80dfd53aec3393fc87c19a48915ed9e23 原文=240025B
# 校验器必需锚 token 153 个逐行保留；恢复全文读 backups/plan.md.20261125-060000.pre-w628

> 重建说明：见 memory.md 顶部。原 1049 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。
==ANCHORS-BEGIN==
(002edaee)…
0138ed52fe954896
0193cf6fbef423cd
(025fc6ce)…
0286cf63bb2aa256
02fc8ab576111cbe
(03a683c9)…
(08356f0a)…
09b879a99726f769
0be5ab3f57d82be9
(0db79316)…
11150fc4f2c0def8
137506f4807eda54
(14e7e947)…
164d01c85834503a
18f916becf89b023
1916cee422803ed9
19846a342617544c
19ae04cfebc556bd
(19c7f506)…
(1f8f23e8)…
200692bc6e17d1c2
2075855bd687acf9
221be715f8824aa4
234311bdc7725949
(23bc6c65)…
(246ce633)…
(24ac27a9)…
252975dfa58fb8f8
27882fe67f197efb
27e9247f73daa2ed
280dcd972b928a2b
28cf8cda41c4e2e7
2d00193f3a0d5fb9
2e60fc8ae26d1bf1
2eb1207d03f04338
2f47ebc34d7839c9
2f6e43292e06a3f3
(31ddc923)…
(31f27c22)…
33d05a53585534a9
35e0430513ffee26
3670acceebb2d4db
3860b08439b2c1ec
(393bb927)…
(39798799)…
3c0ba26e56843ee1
3d1cc5d12b081aa2
3f494e722d94d9fb
40338d6c8edac2e0
403e7e0d9938237c
418bba9dfd41008b
41bd43d8a02aa826
4207e35d604e76cb
47d443876a43ae31
48067e3e45073f4f
4a049226705f32f0
4ac96f5613c9c106
4adfe7b6f1a7aaad
4c8ac2433cb4cc5b
(4d7addb4)…
556645275c120be5
(58a2e4d0)…
(598fe6c7)…
59d80d172c9eb5e3
59f33601e4a36766
5b4dabef5c9db092
5e3a88c8898abef5
(6109796a)…
635a75d0ea3d2e31
66178d37b71c0ee9
667a2c8674b1578c
66ae43c1bc6440db
69605e0dbbdf5b37
6a0c0ac8bc43dd82
6a4a233ca19047d4
6d717adfd372dcbd
6f0e28de63bef643
70568cf8762803f39a49dca3757049915380ce128bde3c7a41045dec5ac52c54
72d7c18843c0cf70
765e3998bdd4af8c
793ade67f1e4735a
7e0a2e5e965cb833
7e50e18357eaea8f
804eb47321530c4a
80715bac40417dff
8334d4dcad9d75db
836c8a3fdbb22f0d
8746d6d88c7313af
8b67ca62e3058493
8c095c9501609a66
(8d764b79)…
8da0ce4a8cfd1f1f
90a716c84c73cc84
90d0019c563a9188
94020bb6343c4aac
97953c9443dabd0f
9a13d504d4fdb395
(9b901b09)…
9d05497b026e298f
a0252a62a4f09a46
a0ab4ec31e20c9dd
a14e64102f1b132b
a3c6188995e51452
(a41581a7)…
(ac3e0163)…
ac9bd30f49fc6c59
afcd52671e3a7eda
b1dbde09d8aa0aef
(b319d76e)…
(b384337d)…
(b3976d51)…
b525cf3fa999ef19
b6798facc0c67c3c
b6842409fa0173d2
b72e518027e28578
bab990c33894afc4
be42979607e2c0f9
be9a2731d17d6b5a
bf12575a82c84b99
(c4e0680f)…
(c5347474)…
c88a0001a4c91775
(ca373c1f)…
caf67356ca7b90fa
cdb1b889839cba38
d01724699cb7d2e0
d061f42a0936fbcb
d2fddd1e721599ea
d4cb506132905b0a
d4d5b3d840ec8dc4
d77afd6dad9db3a1
d8fbe0e5147dd0a2
(d980ba74)…
d9e972ab4a694ed2
db540cb998dd44bd
dbf59e32196ff6e8
(dd3184b5)…
def546785811615f
e0b00fee4509a07f
e2c32dee08caf726
e8bcb6a0345107dd
e98ef6b522a20edc
ec7ceec35f2ce282
(ee4b32f9)…
(ef5cbea6)…
(ef8caca9)…
f3252633851bc65e
f6e4fecc51483750
f71a6773fe531400
f8fe7cccfe314a3e
fb97a648485e870c
fc45670b7e954598
==ANCHORS-END==
## 骨架（原头/尾）
- # plan.md — 任务方案（重建版）
- 
- > 重建说明：见 memory.md 顶部。原 1049 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。
- 
- ### 待用户裁定（阻塞写作）
- - 已闭合：C1 四类边界、C2 性能口径，见上。

## 目标：四新平台真硬件加速内核

- [x] 阶段 1：s390x CPACF（KM/KMC/KMCTR）+ SIGILL/SIGSEGV probe 回退。验证：四平台 C0 rc=0；qemu-s390x KAT 5/5；变异（3/5 红 → 5/5 绿）。真机执行未验证（QEMU 8.2.2 无 CPACF）。
- [x] 阶段 2：riscv64 Zkne/Zknd（aes64esm/aes64es/aes64im）。验证：库级探针 enc/dec 双 PASS；qemu-riscv64（-cpu rv64,v=true,zkn=true,zknd=true）KAT 5/5；变异（3/5 红 → 5/5 绿）。
- [x] 阶段 3（轮次 667 修订）：mips64 原为 portable 降级，理由是"MSA 无 AES 指令 + 运行时语义未验证"。**两条理由均被推翻**：①MSA 虽无 AES 专用指令，但 `vshf.b`+`xor.v`+`and.v` 可合成 S-box，与 LoongArch LSX 同路线；②"运行时语义未验证"是验证方法错误（qemu 默认 CPU 无 MSA 且静默 no-op，且 `vshf.b` 控制寄存器是 `wd` 非 `ws`），实测 `-cpu Loongson-3A4000` 下语义完全正确。已委派子代理实现 MSA AES 内核。
- [x] 阶段 3b（轮次 668）：mips64 MSA AES 内核交付并通过独立验收——`src/sp4/mips64.c` 535 行，`__builtin_msa_vshf_b` + `v16u8` 向量轮函数，四态 CAS probe（`volatile` 输入 + identity shuffle 校验，防静默 no-op）。验证：build rc=0 零警告；`-cpu Loongson-3A4000` 与 `-cpu MIPS64R2-generic` 下 KAT 各 7/7；反汇编 `vshf.b=11`/`xor.v=209`/`and.v=104`/`ld.b=42`/`st.b=21`；毒化 portable 后 MSA 路径仍 7/7 而回退路径 5/7（双向证据）；两处变异（ShiftRows 索引、MixColumns xtime）各 `3 passed, 4 failed`，恢复 `7/7` + `RESTORE_EXACT=yes`。
- [x] 阶段 4：修复假测试（sp4_ops.c 测试 shim 指向 portable）与 memory clobber 缺失。
- [x] 阶段 4b（轮次 645/646）：C8 全表排查余下同型缺陷（mips64:241、loongarch:277），补 poly1305 覆盖缺口测试；四平台 KAT 由 5 项扩为 6 项，变异全部 RED→GREEN。
- [x] 阶段 4c（轮次 647/648）：毒化回退对照确立 riscv64 真 Zkn 在跑（s390x/mips64 变红即证回退）；补 chacha20 独立变异；probe 回退分支三段验证（失效→回退绿→毒化回退红）。
- [x] 阶段 4d（轮次 649）：修复 RISCV64 可用性门控错绑 RVV 的缺陷（Zkn-only CPU 上加速静默失效）；补 `sp4_availability_matches_kernel_extension` 回归测试并做变异证红；四平台 KAT 由 6 项扩为 7 项。
- [x] 阶段 4e（轮次 650）：C8 同型——s390x 门控同样错绑 VX（内核用 CPACF facility 17），已一并改为 table 存在性；s390x 断言因 qemu 报 VX=1 不可证伪，按第16条移除。
- [x] 阶段 4f（轮次 651）：同步下游契约表 `tests/aead/test_backend_reachability.c` 的 `kBackends`（两行改 BACKEND_GATE_TABLE），三配置复验 + ctest 6/6；确认 s390x 全量构建失败属预存在 `D-test-pubkey-preexisting`。
- [x] 阶段 4g（轮次 652）：C8 第三处——LOONGARCH 门控要求 LSX 但内核纯 portable，已改为 table 存在性并同步契约表；PPC64LE 核对无缺陷。四平台 reachability ctest 各 6/6。
- [x] 阶段 4h（轮次 653/654）：C8 收口——x86/ARM/PPC64LE 门控核对无缺陷；修正 s390x.c/loongarch64.c 因门控修复而失效的头注释（C11）。
- [x] 阶段 4i（轮次 655）：补 `aead_sp4_selftest` 缺失的 ghash/poly1305 覆盖（由 6/8 槽位扩至 8/8），差分比对 + 变异红证。
- [x] 阶段 4j（轮次 657）：s390x CPACF 内联汇编编码缺陷修复（寄存器对建模 `s390x_regpair`、`la`→`lgr` 取址、KM/KMC 操作数顺序、CTR 计数器不递增、CBC 链值与尾块、KMCTR 尾块整块长度契约）。验证：反汇编编码与 OpenSSL `aes-s390x.pl` 一致；新增 `scripts/check-s390x-cpacf-encoding.sh` 编码门（已接入 build-all stage 21），两处变异 GREEN→RED→GREEN；四平台 build rc=0 零警告、KAT 各 7/7、reachability 各 6/6。
- [x] 阶段 4k（轮次 658）：C8 同型排查收口——sp4 含手写汇编者仅 s390x/riscv64/ppc64le；ppc64le 用 GCC 约束天然免疫 s390x 的编码缺陷。同时补齐 ppc64le 真路径证据（毒化 portable 后仍绿 = 真 `vcipher` 在跑；去末轮字节反转、`vcipher`→`vcipherlast` 两处变异各 4 红），并把 s390x 尾块整块契约升级为可证伪静态门（`src.s.odd` 必须是字面量 16，变异 RED→GREEN）。
- [x] 阶段 4l（轮次 659）：riscv64 真路径证据补齐——毒化 portable 回退后 7/7 仍绿（真 Zkn 在跑），中间轮 `aes64esm` 操作数顺序对调变异 `7 run, 3 passed, 4 failed`，恢复后 7/7。至此 riscv64 与 ppc64le 双双具备"毒化对照 + 变异红证"。
- [x] 阶段 4m（轮次 660）：ppc64le 接入 CI——`scripts/build-wsl.sh` 参数解析白名单由 2 个扩至 7 个 arch（与既有校验同步，usage 同步）、`scripts/build-all.sh` 增加 ppc64le smoke stage。验证：`build-wsl.sh release ppc64le --no-tests` 配置+构建成功；非法 arch 仍被拒。全量 ctest 路径标注未验证（600s 时限内未跑完）。
- [x] 阶段 4n（轮次 663）：关闭 `D-test-pubkey-preexisting`——`tests/aead/test_pubkey.c` 加 `k` 上界/下界守卫，`--target all` 在 s390x 上首次零错误零警告；变异（去掉上界）RED→GREEN。ppc64le 全量 ctest 实测 71/71（此前 70/71 的 `pq_slhdsa (SIGHUP)` 经取证为后台派发方式造成的假阴性，测试本体重跑 392s 通过）。
- [x] 阶段 4o（轮次 664/664b）：LoongArch64 LSX AES 内核——`loongarch64.c` 以 LSX byte-vector GF(2^8) 轮函数实现 AES-128/192/256 加解密；五个 AES 槽位接入单块 LSX，首次使用以 SIGILL probe 测 `xtime` 后回退 portable；CTR/CBC 按既有尾部语义组合。验证：单块探针 FIPS AES-128 KAT、10/12/14 轮加/解密各 1000 差分、CTR/CBC 尾部和原地语义 PASS；qemu `test_sp4_kat` 7/7；portable 毒化后仍 7/7；ShiftRows 与 MixColumns 两变异各 3/7、恢复各 7/7；C0 `-Werror` 零警告；s390x 编码门 PASS。性能收益与无 LSX 真 CPU 上实际 SIGILL 回退执行仍未验证。
- [x] 阶段 4p（轮次 666）：LoongArch probe 假测试修复——①probe 原用纯 C `xtime`，`-O2` 常量折叠后**零 LSX 指令**，在 `qemu -cpu la464,lsx=off` 下仍报"可用"，首真实调用 SIGILL（KAT rc=132）；②改用真 `vshuf.b` asm + volatile sink；③并发首调因裸 `volatile` 共享 `sigjmp_buf` 而 SIGSEGV（16 线程 rc=139），改用 `aead_atomic.h` 三态 CAS 后 rc=0。验证：lsx=off 下 KAT 7/7、16 线程 rc=0；两处变异均 rc=132、恢复后 rc=0 且 sha256 精确回滚。
- [x] 阶段 4q（轮次 666 C8）：riscv64/s390x probe 补齐并发安全——两者反汇编确认含真 ISA 指令（无常量折叠缺陷），但状态管理同为裸 `volatile` + 共享 `sigjmp_buf`，已一并改用 `aead_atomic.h` 三态 CAS。验证：五平台 build rc=0 零警告、四平台 KAT 7/7、三门全绿。
- [x] 阶段 3b2（轮次 670）：mips64 probe 并发首调实测——16 线程 barrier 同步首调 `mismatches=0`（MSA/回退/无 MSA 编译三路径密文一致）；CAS 变异用 2x2 故障注入矩阵证明 load-bearing（`CAS+fault` rc=0 vs `BARE+fault` rc=-6 core dump）。
- [x] 阶段 3b3（轮次 671）：s390x / riscv64 probe 并发首调实测——各 8 线程 barrier 首调 `mismatches=0`；s390x 首次覆盖 `ABSENT` 分支（qemu 无 CPACF 必走此路），变异 M1（失败也存 READY）→ `rc=-4` core dump，M2（自旋条件反转）阴性对照 → `rc=0`，`VERDICT: PROVEN`。ppc64le 无 probe，用 HWCAP2 `PPC_FEATURE2_VEC_CRYPTO` 门控，无同型缺陷。
- [x] 阶段 4r（轮次 672）：s390x 编码门补 KMCTR 契约——原门只覆盖 RRE（KM/KMC）格式，对 RRF 格式（KMCTR）零覆盖。新增两条断言：操作数顺序 `dst,src,ctr`、计数器操作数必须是私有 `cblk` 而非调用方 `ctr`。变异 M1（交换顺序）/M2（改计数器来源）各使门 `RESULT: FAIL`，恢复 `RESULT: PASS` + `RESTORE_EXACT=yes`。门由 8 项扩至 10 项，新 sha=`b30c9b43…`。
- [x] 阶段 4s（轮次 673）：s390x 编码门补 CPACF 参数块布局（第三层契约）——新增 KMC `{ivec[16],key[32]}` 布局与 KMCTR "仅 key" 三条断言，用 `awk` 限定函数作用域。变异 M3（ivec→param+16）/M4（CTR param 混入计数器）各使门 FAIL，恢复 PASS + `RESTORE_EXACT=yes`。门 10→13 项，新 sha=`8c402a6f…`。
- [x] 阶段 4t（轮次 674）：sp4 CTR 测试补计数器终值断言——原测试只比对密文（乱序 + 原地 + 0..300 全长 × 3 密钥），从不验 `ctr[]` 终值，导致"计数器不推进/推进两次"这类缺陷在 KAT 下全绿。补三处断言（乱序终值、原地终值、`0xff…ff` 全进位链）。决定性变异"密文正确仅终值错" → `sp4_ctr_differential` 2709 处失败；M1/M2 各 `4 passed, 3 failed`。`test_sp4.c` 新 sha=`03c7a9e3…`。
- [x] 阶段 4u（轮次 675）：C8 同型——sp4 CBC 测试补 IV 链终值断言（加密/乱序解密/原地解密三处）。过程中自身犯两错并纠正：①首版把参考值 `iv2` 重置导致六平台同时 `6 passed, 1 failed`（全平台同红=断言写错）；②首版变异打在 riscv64 未执行的 portable 回退分支上，必然不红。变异 M1（删 `memcpy(iv,out+off,16u)`）→ 15 处失败；M2（解密链值 `ct`→`out+off`）→ 30 处失败。`test_sp4.c` 新 sha=`836b63d4…`。
- [x] 阶段 4v（轮次 676）：riscv64 CBC 私有尾部路径清除——五后端中唯一有 `if (off < len)` 的分支（不可达且解密尾部读未初始化 `ct[rem..15]` 并写进 IV）。已删除使五后端同构；补不变量断言（非整块长度 `{1,15,17,31}` 下加密/解密与 portable 逐字节一致）。变异恢复该路径 → `sp4_cbc_differential` 各 8 处失败。`riscv64.c` 新 sha=`26c97ded…`、`test_sp4.c` 新 sha=`c1425790…`。
- [x] 阶段 4w（轮次 677）：CBC `len=0` 边界补入——主循环从 16 起步导致空输入从未被测；非整块集合由 `{1,15,17,31}` 扩为 `{0,1,15,17,31}`。变异（`len==0` 时篡改 iv）→ `sp4_cbc_differential` 恰好 1 处失败，精确对应新增长度。另用独立探针确认五后端在非法 rounds `{0,1,9,11,13,15,16,99}` 上均与 portable 一致（`mismatches=0`）。`test_sp4.c` 新 sha=`4165c989…`。
- [x] 阶段 4x（轮次 678）：未对齐缓冲区不变量——原所有 KAT 均用编译器对齐的 static 数组，从未测过未对齐指针，而 `mips64.c:87-89` 注释声明"容忍未对齐"。补偏移 1/2/3 字节的 CBC/CTR 断言（比对密文 + 链值终值）。变异（mips64 `mips_msa_load` 直连 `ld.b`）→ `sp4_cbc_differential` 47 处 + `sp4_ctr_differential` 1800 处失败。同时排除一个伪缺陷：ppc64le `vec_st` 实际编译为 `stxvd2x`（无对齐要求），未做无依据改动。`test_sp4.c` 新 sha=`af6b81b1…`。
- [x] 阶段 4y（轮次 679）：s390x CPACF 参数块 8 字节对齐显式化——实测 `uint8_t param[N]` 仅靠 GCC 启发式恰好 8 字节对齐（`mod 8=0, mod 16=8`），而 CPACF 以 `stmg` 双字读参数块。三处 `param[]` 加 `aligned(8)`，并接入编码门（未带 `aligned(8)` 即 FAIL）。门变异红证 PASS→FAIL→PASS。门 13→14 项，`s390x.c` 新 sha=`a123f8f6…`、门新 sha=`475afc94…`。
- [x] 阶段 4z（轮次 680）：sp4 CBC 差分补全三种密钥长度——`sp4_cbc_differential` 原硬编码 AES-128（`test_sp4.c:193`），而五后端 192/256 各有独立 `rounds` 分支。**先证假绿**：mips64 CBC 加密强制 `rounds=10` 后该测试仍 `[ OK ]`，仅 `sp4_backend_compiled_and_selftest` 红。补 `key_lens[3]={16,24,32}` 循环后同一变异报 `52 failed check(s)`，恢复 `7/7`+`RESTORE_EXACT=yes`。C8 排查：ARM/x86 的 CBC 早已覆盖三种密钥，仅 sp4 有缺口。`test_sp4.c` 新 sha=`e9a2ad01…`。
- [x] 阶段 4aa（轮次 681）：sp4 GHASH 公开测试从零覆盖补到全长度差分——`ops->ghash` 在 `tests/sp4/*.c` 中零引用，且 `sp4_check_ghash` 只测单个 16 字节整块，覆盖不到 `aead_ghash_soft` 的多块循环/零填充尾块/`acc` in-out 三重语义。**先证假绿**：riscv64 ghash 丢弃尾块后全套 `7 run, 7 passed`。新增 `sp4_ghash_differential`（`len ∈ [0,320]` × zero/0x5a 双种子），同一变异报 `600 failed check(s)`，恢复 8/8。测试项 7→8。`test_sp4.c` 新 sha=`feb92f79…`。另：本轮误用重复时间戳覆盖了轮次 680 的四个记忆快照，已在 process.md 显式标注"原锚不可验证"并把实际文件改标为 `.pre-w681`。
- [x] 阶段 4ab（轮次 682）：三次阴性结论，零代码变更——①SP4 use-counter 埋点由 `SP4_MAKE_SHIMS`（`sp4_ops.c:67-99`）宏生成，字面量 grep 必然落空，五后端实际均完备（`nm` 证实 8 个 shim 符号）；②CBC 原地加密断言不可证伪（五后端均先构造临时块再写 out，变异无法只破坏原地路径），按第16条移除；③CTR 分段调用链已被轮次 674 的计数器终值断言覆盖（变异触发 4260 处失败）。三项均入 discover.md。
- [x] 阶段 4ac（轮次 684）：SP4 use-counter 契约补断言——`sp4_selftest.c:8` 声称"内核正确但从未派发由 use-counters 捕获"，但 `tests/sp4/*.c` 零引用计数器，删掉 CTR shim 的 `note_use` 后全套 `8 run, 8 passed` 假绿。新增 `sp4_use_counts_follow_executed_kernel`（块槽位 + CTR 槽位各做"本后端槽必须增长 / SOFT 槽必须不动"双向断言）。两次独立变异各触发 1 处失败，恢复 9/9。测试项 8→9。`test_sp4.c` 新 sha=`4cbfd48c…`。另：备份脚本的 `[ -e ]` 防覆盖守卫本轮首次生效，阻止了轮次 681 那类时间戳冲突事故。
- [x] 阶段 4ad（轮次 685）：移除恒真断言 `f(x)==f(x)`——`test_sp4.c:110` 的 `available(be) == available(be)` 因被调函数无副作用而恒真，不是"环境不可证伪所以不加断言"的诚实表达。改为五后端各一条 `available(<具体后端>) != 0`（s390x/ppc64le/loongarch64 首次获得可用性断言），并在注释里写明"能抓门控被关掉、抓不到门控绑错位"（后者由 `test_backend_reachability.c` 静态门表覆盖）。控制实验：PPC64LE 门控 `return 0` 时旧测试 9/9 假绿，加断言后 1 处失败，恢复 9/9。另修复控制实验脚本"构建失败仍运行旧二进制"缺陷（`BUILD_RC=2` 时曾误读为测试通过）。`test_sp4.c` 新 sha=`823007b9…`。
- [x] 阶段 4ae（轮次 686）：SP4 表 SM4 三个透传槽位补覆盖——槽位 5/6/7 由 `SP4_SM4_SLOTS`（`sp4_ops.c:44-47`）填成 portable 内核实指针，但 `grep sm4 tests/sp4/*.c` 为空。构造变异"encrypt/decrypt 两行对调"（编译合法）后全套 `9 run, 9 passed` 假绿。新增 `sp4_sm4_differential`：绝对 KAT 取 `tests/vectors/kat_sm4.h` 的 GB/T 32907-2016 A.1 向量钉住方向，CTR 做 `len ∈ [0,128]` × 原地/非原地 ×（密文 + 计数器终值）差分。同一变异报 `2 failed check(s)`，恢复 10/10。测试项 9→10。`test_sp4.c` 新 sha=`5aeadc2f…`。另：曾误判"SM4 槽位为 NULL 会导致 `aead_key.c:66` 报错"，读源码后已撤回。
- [x] 阶段 4af（轮次 687）：`bench_sp4` 采样方法学修复——该基准在 `tests/sp4/CMakeLists.txt:16` 被构建但从不注册 ctest，ppc64le 平台连二进制都不存在，其余四平台从未运行。且 `bench_sp4.c:2,11` 声称 A/B/B/A 交错，实际 `:196-213` 是"跑完 9 次 A 再跑完 9 次 B"的成批采样，正是 `docs/performance.md:33` 禁止的模式。改为三组真交替配对宏 + `order[]` 采样序自校验（不交替即 `return 1`）。红证：塌缩交错后 `RUN_RC=1` 并报 FAIL，恢复 `RUN_RC=0`。五平台 `bench_sp4` 全部构建通过并正常输出。`bench_sp4.c` 新 sha=`b680ee07…`。
- [x] 阶段 4ag（轮次 688）：头注释引用的度量产物不存在——`aead_sp4_internal.h:204` 曾写 "See build/sp4-<isa>/REPORT.md"，该文件从未存在（`find build -name REPORT.md` 仅有 perf-floor-gate 下两个无关文件），全仓确认这是唯一一处 `build/...` 外部引用。实测四平台 `bench_sp4` 的 ChaCha20 行（1.00x/1.00x/1.00x/2.50x）证明原结论成立，但证据链断裂。已改为说明 + 可复现指令（`tests/sp4/bench_sp4`）。同时核实 `:64` 的 "byte-identical for every key length" 声明**有守护**（loongarch64/mips64 回退路径经 `sp4_cbc_differential`/`sp4_ctr_differential` 的三种密钥覆盖），非缺口。`aead_sp4_internal.h` 新 sha=`841a28e2…`。
- [x] 阶段 4ah（轮次 689）：loongarch64 probe 验证强度核查——两段合证（毒化回退仍全绿 = LSX 真在跑；同毒化 + probe 强制 ABSENT → 5 处失败 = 毒化有载荷）确认 LSX 路径确实执行。但"补 shuffle 结果校验"尝试**失败**：`-cpu la464,lsx=off` 触发 SIGILL 而非静默 no-op，校验代码到不了，变异无法变红，按第16条精确回滚（`loongarch64.c` 恢复 sha `bfc4e03f…`）。改为只修注释，如实写明"本 probe 证明编码被接受执行，不证明结果正确"，并把 mips64 校验结果的真实理由（真机存在静默忽略现象）写清。`loongarch64.c` 新 sha=`182318a4…`。另：独立探针路线因工具链取证困难（实际用 clang 18.1.3，非 gcc）且与两段合证重复，已放弃。
- [x] 阶段 4ai（轮次 690）：库内自检补 SM4——轮次 686 只补了公开测试，`aead_sp4_selftest`（发布 API `aead_backend_selftest()` 的实现）仍完全不检查 SM4 槽位。变异"SM4 槽位对调"时 `sp4_backend_compiled_and_selftest` **通过**，只有 `sp4_sm4_differential` 红。新增 `sp4_check_sm4`（GB/T 32907-2016 A.1 绝对向量，encrypt/decrypt 两方向），同一变异现在使自检也红（`8 passed, 2 failed`）。`sp4_selftest.c` 新 sha=`875513d0…`。另：变异脚本恢复源码未重建导致下一个门读到陈旧产物（`[D-stale-binary]` 第三条路径），重建后六种 KAT 全 10/10。
- [x] 阶段 4aj（轮次 691）：`verify-isa-flags.sh` 补 SP4 per-file ISA 开关验证——该脚本是唯一验"编译标志真的传到编译器"的工具，但 `DUMMIES` 只含 x86/arm，五个 SP4 ISA 零覆盖；而 `build-all.sh` 的 SP4 门验的是指令编码与运行时行为，标志丢失导致回退时两者都可能照过。新增三段 `sp4_case`（`-mlsx` / `-mmsa` / `-mcpu=power8 -maltivec -mvsx`），变异禁用规则后两处 `FAIL ... got none`，基线对照确认既有段落输出不变，总 `RESULT: PASS`。过程中修复自身引入的两处回归（正则截断 `=value`、`contains()` 整词匹配）与一处错误断言（ppc64le 走 `CMAKE_C_FLAGS_INIT`，per-file 规则冗余）。`verify-isa-flags.sh` 新 sha=`7d576781…`。未接入 `build-all.sh`（耗时取舍，待决）。
- [x] 阶段 4ak（轮次 692）：新建 SP4 指令级静态门——六脚本中只有 `verify-isa-flags.sh` 覆盖 SP4（轮次 691 补），四个 ISA 的指令是否真在产物里**零验证**。`scripts/check-sp4-isa-mnemonics.sh` 断言 riscv64 `aes64es≥4`/`aes64im≥2`、mips64 `vshf.b≥8`、loongarch64 `vshuf.b≥20`、ppc64le `vcipher≥50`/`vncipher≥8`，已接入 `build-all.sh` stage 24。**判据经两次重写**：初版 `>0` 是假测试（短路 LSX 内核到 portable 后 26→1 仍 OK，KAT 10/10 全绿）；改数量下限后同一变异报 `FAIL 1 < min 20`。按符号隔离路线因四种 objdump 不支持而放弃。`check-sp4-isa-mnemonics.sh` 新 sha=`d7b26f2b…`、`build-all.sh` 新 sha=`9ceaa023…`。
- [x] 阶段 4al（轮次 693）：孤儿门清理——扫 44 个 `scripts/*.sh` 与 `build-all.sh` 的调用关系，发现轮次 691 补的 SP4 标志断言所在的 `verify-isa-flags.sh` **从未被任何流程执行**（ORPHAN），`verify-isa-claims.sh` 同样。两门接入 `build-all.sh` stage 25/26（实测 31.4s / 0.245s，无需 `--quick` 例外）。三变异红证：删 `-mlsx`→`FAIL loongarch64.c expected -mlsx, got none`；删 `-mmsa`→`FAIL mips64.c`；剥离 35 个 `_mm512`→`FAIL xts_vaes512.c no _mm512 intrinsic`；恢复后双 PASS。同时纠正注释里"claims 门覆盖 SP4"的跨域虚假声明（它只扫 `src/x86`）。`build-all.sh` 新 sha=`1d98ddf8…`。
- [ ] 阶段 4am（候选）：处理剩余 ORPHAN 门——`check-doc-pair-consistency.sh`、`check-header-self-containment.sh`、`isa-patterns.sh`、`perf-floor-gate.sh`、`thread-safety.sh`、`verify-s390x-gate.sh`、`oracle-diff.sh`、`qemu-cross-suite.sh` 等。**必须先读 SP332/SP338 报告避免重复接入**（SP338 已接入 3 个到 `check-doc-gates.sh`）。
- [x] 阶段 4am（轮次 694）：ppc64le vpmsumd GHASH 内核——五个 SP4 后端里最后一个无 GHASH 硬件的。实测 `vpmsumd` 语义为**对角逐元素**（结果元素 k = a[k]*b[k] 低 64 位，跨项不参与），非 x86 pclmulqdq 的交叉语义；GCM 反射序映射为**字节内比特反转、不重排字节**。内核四调用重组 + `0x87` 两段折叠。变异：折叠常数 0x87→0x1b → 640 处失败；删 f2 二次折叠 → 625 处失败（该 bug 开发中真实发生）。**三次假测试排查**后确认"槽位指向哪个内核"在运行时不可观测（shim 抹掉该信息），改为静态双检：`nm` 看对象未定义引用 + 源码要求两张表各引用一次；M4（只回退 shipped）/M5（全回退）均 FAIL，恢复 PASS(9)。`ppc64le.c` 新 sha=`b73d75fe…`、`sp4_ops.c`=`66baea93…`、`aead_sp4_internal.h`=`040ef8af…`、`check-sp4-isa-mnemonics.sh`=`c929017c…`。
- [ ] 阶段 4an（候选）：s390x / riscv64 / loongarch64 的 GHASH 内核目前只是 `aead_ghash_soft` 的薄包装（`riscv64.c:353`），即**槽位指向自己的符号但不含 ISA 指令**。这是与 ppc64le 同型的"名义硬件加速"。需逐个判定：该 ISA 是否有可用的无进位乘法（s390x 有 KIMD/KLMD 但无 GHASH；loongarch64 LSX 可用 `vshuf.b`+标量组合；riscv64 无 Zk 的 GHASH 指令）。判为不可优化的必须在头文件中如实写"portable passthrough"而非现状的沉默包装。
- [x] 阶段 4an（轮次 695）：GHASH 覆盖真相核查——轮次 694 以为"五个后端都有 GHASH 符号 = 5/5 硬件覆盖"，实际只有 ppc64le 是真内核，另外四个是 `aead_ghash_soft` 的一行透传。逐个用编译器/汇编器做能力存在性实验：**riscv64 有**（`-march=rv64imafdc_zkn_zknd` 已蕴含 Zbkc，`clmul`/`clmulh` 可直接生成），已实现真内核 + 独立 `zbkc` probe 标志；**s390x / mips64 / loongarch64 无**（CPACF 无独立 GHASH function code、MSA 汇编器拒绝 clmul 类助记符、LoongArch 无对应内建且位串 GF(2) 乘法编译后零向量指令），三处改为如实写明 "Portable passthrough, deliberately" 并附实测依据。变异：折叠常数错→640 失败、删 f2 折叠→625 失败、错误比特序映射→640 失败；M4（强制走 soft）仍 10/10 绿，与 ppc64le 同型，由静态门兜底。指令门扩到 12 项。`riscv64.c` 新 sha=`e1131f1d…`、`check-sp4-isa-mnemonics.sh`=`01539570…`。
- [x] 阶段 4ao（结论修正）：轮次 694 的"五后端 GHASH 硬件覆盖补齐"是错误结论，正确表述为"ppc64le + riscv64 两个真硬件内核，其余三个如实降级"。已在轮次 695 的 process 记录中标注修正。
- [x] 阶段 4ap（轮次 696）：LoongArch LSX / MIPS64 MSA 向量 ChaCha20——审计发现四后端 ChaCha20 与 Poly1305 全是透传（只有 ppc64le 有 VSX 内核），而 mips64/loongarch64 都具备向量能力。实现四路并行（转置状态、每通道计数器、keystream 临时缓冲），loongarch64 用 `vector_size(16)` u32 + `-mlsx` 生成 `vadd.w`/`vxor.v`，mips64 用同结构 + 显式小端存储（大端平台）。变异：LSX M1/M2 各 514 失败、M3（keystream 直写 out）257 失败；MSA M1/M2/M3 各 514 失败；两边 M4（强制回退）均 10/10 绿（已知边界）。指令门扩到 14 项。`loongarch64.c` 新 sha=`9a079bf2…`、`mips64.c`=`943df359…`、`check-sp4-isa-mnemonics.sh`=`0b116728…`。
- [x] 阶段 4aq（轮次 696）：变异脚本的构建失败盲区——M3 首版触发 `-Werror=unused-function` 导致 `BUILD_RC=1`，而脚本只打印 RC 就继续运行**旧二进制**，其残留失败输出被误读为"变异被抓到"。改为"保留调用点、翻转函数内部实现"的变异，并规定脚本必须在 `BUILD_RC != 0` 时打印编译错误并跳过运行。
- [ ] 阶段 4ar（候选）：s390x / riscv64 的 ChaCha20 与全部 Poly1305 仍为透传。s390x：z/Architecture 的向量密码设施没有 ChaCha 指令，需确认为"不可优化"。riscv64：RVV 可做 ChaCha20，但当前 `-march` 未启用 `v`，且项目注释明确"id 门控于 V 扩展而非向量内核"——需判定是否引入 RVV 内核与其运行时探测。
- [x] 阶段 4as（轮次 697）：s390x VX ChaCha20——`-march=z13 -mzvector` 可生成 `vl/vst/vaf/vx/verllf`，但会给整个 TU（含 AES 标量路径）加上 z13 要求；实测**不加任何标志**用 `"v"` 约束内联汇编也能编码 VX，故只在 helper 内写汇编。**关键发现**：缺 VX 的 CPU（qemu `-cpu z900`）对 VX 指令报 **SIGFPE（信号 8）**而非 SIGILL，现有 CPACF probe 接不住，遂新增独立 `s390x_vx_probe`（SIGILL+SIGSEGV+SIGFPE 三 handler + 实际算术结果判定）。RFC 8439 §2.1.1 四分之一轮向量精确匹配验证 helper。变异：rotl 16→15 / 广播计数器 / 大端字存储各 514 失败；M4 首版 `if(1)` 触发 `-Werror=unused-function` 被正确判为"变异无效"，修正为"probe 恒 absent"后 10/10 绿（已知回退边界）。指令门扩到 16 项。`s390x.c` 新 sha=`bc155b62…`、`check-sp4-isa-mnemonics.sh`=`1e668abf…`。
- [ ] 阶段 4at（候选）：riscv64 ChaCha20 仍为透传。RVV 可做四路并行，但需改 `-march` 启用 `v` 并加运行时探测；项目现有注释明确"id 门控于 V 扩展而非向量内核"，需先确认 qemu `-cpu rv64,v=true` 下的 RVV 语义与工具链支持。
- [ ] 阶段 4au（候选）：Poly1305 在五个后端全部透传。需逐个判定：s390x（z/Architecture 有 vector 整数乘）、riscv64（Zk 无相关，M 扩展有 64x64）、mips64（MSA 有 32 位乘）、loongarch64（LSX 有 32 位乘）、ppc64le（VSX 有 32 位乘）。Poly1305 用 26 位限肢，天然适合 32 位向量乘。
- [x] 阶段 4au（轮次 698）：riscv64 RVV ChaCha20——`-march` 是翻译单元级，给 `riscv64.c` 加 V 会让同文件的 Zkne/Zknd AES 与 clmul GHASH 也要求 V，而"有 Zkn 无 V"是合法 profile。新建独立 TU `src/sp4/riscv64_rvv.c`（唯一带向量 march 的 SP4 文件），`sp4/*.c` 为 glob 故自动纳入；无 RVV 构建时该文件提供 portable 实体，表可无条件引用。RVV 类型不能作数组元素（16 个具名标量）、GCC 13 无 `vror`（用移位+或）。变异 M1/M2/M3 各 514 失败、M4（恒 absent）10/10 绿。门脚本两处修复：`verify-isa-flags.sh` 标志正则缺 `_` 导致 `rv64imafdc_zkn_zknd` 被截断；新增 `sp4_case_absent` 否定断言（M5 放宽规则 → FAIL、M6 禁用规则 → FAIL）。指令门扩到 17 项。新 sha：`riscv64_rvv.c`=`ff04140a…`、`CMakeLists.txt`=`c4a50719…`、`verify-isa-flags.sh`=`c19d0833…`。
- [ ] 阶段 4av（候选）：Poly1305 在五个后端全部透传。它是串行 MAC（h 逐块依赖），向量化收益低于 ChaCha20/AES，但仍可用 26 位限肢做 32 位向量乘。需逐个评估 ISA 的 32 位向量乘支持与串行依赖的实际加速比，并注意 s390x VX / riscv64 RVV / mips64 MSA / loongarch64 LSX / ppc64le VSX 各自不同的乘加指令形态。
- [x] 阶段 4aw（轮次 699）：注释符号门——`src/aead/aead_ccp.c` 注释声称 Poly1305 bulk 走 `aead_poly1305_blocks_*`（全仓 0 命中，真实入口 `aead_poly1305_absorb_ifma` 且不经 backend 表）；`src/core/bn_internal.h` 把 `aead_bn_sub_n()` 列入分支无关名单（真实名字 `aead_bn_sub`）。两处注释已改为实际情况。新建 `scripts/check-comment-symbols.py` 接入 stage 27：只检 `name(` 与 `name_*` 两种形态，符号宇宙剔除注释与字符串，历史/提案措辞豁免。**判据经两次重写**：首版把注释文本纳入宇宙 → M1/M2 全绿（假测试）；第二版裸标识符 → 108 误报，收窄后仍 18 处；最终只保留两种高置信形态。变异 M1/M2 均 FAIL、M3（真实符号）/M4（历史提及）均 PASS。`aead_ccp.c` 新 sha=`fa8e1a08…`、`bn_internal.h`=`facece53…`、`check-comment-symbols.py`=`a2f383ed…`、`build-all.sh`=`a96c63c6…`。
- [x] 阶段 4av（轮次 699 结论）：Poly1305 加速**判定为低收益且不具备条件**——逐 ISA 实测宽乘：s390x `msgr` / ppc64le `vmuluwm` / riscv64 `vwmulu.vv` 可用，但 **loongarch64 LSX 与 mips64 MSA 无可用 32→64 宽乘**；手写 44 位 3-limb 对照实现与 RFC 8439 向量 **MISMATCH**，故未提交任何代码。串行依赖决定其收益量级远低于 AES/ChaCha，且 AEAD 热路径用的是增量状态而非 `ops->poly1305` 一次性槽。若有后续需求需从 44 位实现的正确性重新推导。
- [x] 阶段 4ax（轮次 700）：文档一致性门语言盲区——`check-doc-pair-consistency.py` 的 `code_only()` 把 C 预处理指令当注释删除，667 个 ```c 围栏里的 `#include`/`#define`/`#if`/`#pragma` 共 **164 行、78 种形态**从未进入比较（旧 3049 行 → 新 3213 行）。修复：`fences()` 返回 `(lang, body)`；新增 `HASH_COMMENT_LANGS` 限定 `#` 为注释的语言；新增 `strip_line_comment()` 按引号状态剥 `//` 尾注释；围栏语言本身纳入断言。变异 M1（`#include` 头名漂移）/ M2（`#define 832u→830u`）/ M3（`cpp→cxx`）全红；M4（尾注释）/ M5（`/* */` 行）全绿；旧门对照 M1 为假绿（`PASS -- 29 pairs`）。孤儿 `.sh` 标注 SUPERSEDED 但**不删除**（它只扫 docs/api、无过期检测，接入会降级）。新 sha256：`check-doc-pair-consistency.py`=c6c12c09…、`.sh`=86c3ae2b…。
- [x] 阶段 4ay（轮次 701）：孤儿门分类接入——`[BASH:w701_orphans.sh]` 扫出 14 个 ORPHAN，按头注释三分：3 个常设门（`digest-ship-check.sh` 4s / `check-cxx-matrix.sh` 8s / `thread-safety.sh` 35s）、4 个任务专用门、7 个一次性工具或生成器。接入 `build-all.sh` stage 28/29（常跑）与 stage 30（TSan，受 `--quick` 门控）。变异红证：M1 未用静态函数→`FAIL src/soft/md5_soft.c`；M2 hpp 内调用未声明函数→`PASS=0 FAIL=28`；M3 `wait_for_go()` 内非原子自增→`ThreadSanitizer: data race ...:190` + `exit 66`，恢复后 771 点全绿。**首版 M3 注入失败**（计数器置于文件顶部无人调用，TSan 自然无报告）——变异必须注入真正被多线程执行的路径。孤儿 14→11。新 sha256：`build-all.sh`=6b2ed3d7…、`digest-ship-check.sh`=ba846c40…、`check-cxx-matrix.sh`=e3e01cf8…、`thread-safety.sh`=c0fb3e0d…。
- [x] 阶段 4az（轮次 702）：变异红证常规化——`aead-mutation.sh`（7 条变异，83s）接入 `build-all.sh` stage 31（`--quick` 跳过）。**反向验证**：临时插入 no-op 变异后脚本报 `MUTATION-SETUP-FAILED probe-noop` 且 `rc=1`，恢复后 7 红 7 绿 —— 证明它拒绝"改坏不生效"的假变异。新 sha256：`build-all.sh`=0dea9a02…、`aead-mutation.sh`=355e3326…。
- [x] 阶段 4ba（轮次 703）：摘要层变异门——`digest-mutation.sh`（10 条变异，65s）接入 stage 32。**tier 维度经反向验证为真**：把 `sha256-k0-shani` 的 tier 从 `shani` 改为 `soft` 后报 `NOT DETECTED` + `rc=1`，证明 soft tier 看不见 `src/x86/sha256_shani.c` 且 tier 参数确实决定执行层；恢复后 10 红 10 绿。新 sha256：`build-all.sh`=0503d140…。
- [x] 阶段 4bb（轮次 704）：SUMMARY 隐瞒跳过阶段——`summary()` 只统计 PASS/FAIL，11 处跳过路径只 `echo` 不登记，导致 `--quick` 与"全量全过"在报告上完全一样。新增 `skip_stage()` + `SKIPPED_STAGES` + `SKIP` 行 + `skipped:` 计数，11 处调用点全部改登记。变异 M1（删 SKIP 循环）/ M2（删数组 append）均 `detected-skip-report=NO`，恢复 `yes`，`RESTORE_EXACT=yes`。新 sha256：`build-all.sh`=e6b53d66…。
- [x] 阶段 4bc（轮次 705）：静默跳过静态门——扫描发现 `gcc debug native + ASan/UBSan`（`QUICK=1` 时）与 `clang release aarch64 (optional)` 两处**无 else 分支的静默跳过**，均已补 `skip_stage`。新建 `scripts/check-skip-recording.py` 接入 stage 33：任何 `QUICK`/`RUN_QEMU`/`RUN_MSVC`/`have_qemu`/`have_clang` 门控块必须含 `skip_stage`，裸 `echo "== skipping` 直接 FAIL，含 `exit [1-9]` 的致命前置条件豁免。变异 M1（静默门）→ `FAIL ... in 12 gate(s)`；M2（echo 替代）→ `FAIL ... uses echo instead of skip_stage`；M3 恢复 PASS(11)，`RESTORE_EXACT=yes`。新 sha256：`build-all.sh`=fe46123b…、`check-skip-recording.py`=5b519024…。
- [x] 阶段 4bd（轮次 706）：跳过门扩展到 `rebuild-known-trees.sh` 并**再次发现同型缺陷**——absent 树用 `continue` 跳过且不登记，全部 absent 时仍 `RESULT: PASS`。已补 `SKIPPED` 数组与 summary 渲染。门新增两条不变式：①SKIP 打印 ±3 行内必须有登记；②收集了跳过就必须渲染。判据迭代 4 次（v3 有 2 处 summary 误报，v4 用 `SUMMARY_RE` + 上溯一行解决）。变异 M1（还原旧 continue）→ `announces SKIP with no record`；M2（只删渲染行）**变异无效** → 补出不变式②；M2b（删渲染+计数）→ `collects skips but never renders them`。新 sha256：`rebuild-known-trees.sh`=de621178…、`check-skip-recording.py`=1e611281…。
- [x] 阶段 4be（轮次 707）：use-counter 覆盖补全——测试名声称覆盖全部槽位，实际只测 2 个。逐一删除 note_use 实测：slot 1/5/6/7 删掉后仍 10/10 全绿。补测 slot 1（解密）、3（CBC 加密）、4（CBC 解密）、5（GHASH）、6（ChaCha20）、7（Poly1305），每项双向断言（本后端增长 / SOFT 不动）。六变异全部 `9 passed, 1 failed` RED，恢复 `10/10` GREEN，`RESTORE_EXACT=yes`。**过程中两个脚本假绿**：缺 `-L` sysroot 导致基线 `rc=255` 却被误判为通过；VERDICT 分支写反。均已修。新 sha256：`test_sp4.c`=07818894…。
- [x] 阶段 4bf（轮次 708）：selftest 槽位覆盖核查——系统性比对 18 个字段，slot 7 `sm4_ctr` 唯一未覆盖（其余 NULL 槽位不在职责内）。尝试补 `sp4_check_sm4_ctr` 后**变异证明它是同义重复**：`SP4_SM4_SLOTS` 发布的就是 `aead_sm4_ctr_soft` 本身，"与 soft 差分"是同一函数和自己比。已精确回滚至 sha `875513d0…`（与轮次 690 一致）。slot 7 的真实守护在 `tests/sp4/test_sp4.c:649` 的 `sp4_sm4_differential`，`[BASH:w708_probe.sh]` M2 证明其有效（`9 passed, 1 failed`）。
- [x] 阶段 4bg（轮次 709）：`sp4_sm4_differential` 的 CTR 半证实为同义重复——`ks[0]^=0xa5` 同时污染两条路径后仍 GREEN（slot 7 发布的就是 `aead_sm4_ctr_soft`）。上轮 M2 抓到的是 in-place 差分（`test_sp4.c:657`），不是算法正确性。已补 64 字节绝对向量（`sm4_mode_vectors.h` 的 `sm4-ctr`）。变异：语义错误 → `cout == cwant` RED；in-place 隐患 → `got == ref` RED。`RESTORE_EXACT=yes`。附带查明 `test_modes_modes` 未抓是因为 x86 走 GFNI 后端（`aead_sm4_gfni_ctr`），非缺陷。新 sha256：`test_sp4.c`=739848f0…。
- [x] 阶段 4bh（轮次 712）：GHASH / Poly1305 差分测试的同义重复审计——沿轮次 708-709 的 SM4 结论，逐个确认 `sp4_ghash_differential`（`test_sp4.c:748`）与 `sp4_poly1305_differential`（`test_sp4.c:558`）的比较对象。按大括号配平取完整函数体后确认：GHASH 只有 riscv64（`riscv64_ghash_block`，zbkc）与 ppc64le（`ppc_ghash_block`，vpmsum）是真内核，s390x/mips64/loongarch64 是单行 `aead_ghash_soft` 转发；Poly1305 五后端**全部**是 `aead_poly1305_soft` 转发（含 riscv64 的 `riscv64.c:520-524`）。红证：GHASH 在 riscv64 上两处语义变异（`acc[15]^=1`、关闭 partial-tail）各报 `FAIL :770/:778`；Poly1305 两处语义变异（入口 `tag[0]^=1`、返回前 `tag[15]^=0x80`）**均 GREEN**，即结构性不可证伪。修复方式为如实标注边界而非添加无法失败的断言；两者各自的正确性已由 `tests/api/test_api_poly1305.c`、`tests/api/test_be_kat.c:79`、`tests/soft/test_ghash_soft.c` 独立守护。另核查 `aead_backend_provides_ghash` 仅存在于 `.opencode/recovered/`，当前源码无此 API。新 sha256：`test_sp4.c`=e157c4f6…。自身错误：首版扫描脚本只截函数前 700 字符，把 riscv64 的真内核误判为透传；改为大括号配平后纠正。
- [x] 阶段 4bi（轮次 713）：ChaCha20 计数器回绕覆盖——横向比对三个 bulk 差分测试的参数维度后发现 `sp4_chacha_differential` 只传 `counter=1u`（`[BASH:w713_chacha.sh]` 正则提取证实）。**先证假绿**：把 ppc64le 向量内核基准计数器截为 16 位，该测试仍 `1 run, 1 passed`。补 `wrap_bases[3]={0xfffffffe,0xffffffff,0xfffffffd}` 覆盖回绕区，每基做"槽位 vs portable 差分"+"再加密还原明文"。红证：M1 截 16 位 → `FAIL :574`；M2b 车道饱和而非回绕 → `FAIL :574`；M3 等价重构（交换 `vec_add` 操作数）→ GREEN 阴性对照。五平台（含 mips64 无 MSA）各 `1 run, 1 passed`。**自身重大失误**：`w713_chacha.sh` 备份 `chacha20_soft.c` 却变异 `ppc64le.c`，导致 `/* M2 */` 残留、且后续三个脚本的 `RESTORE_EXACT=yes` 全为假绿；收尾逐文件复核 sha 时发现（`ppc64le.c`=`2a750eef…` vs 稳定锚 `b73d75fe…`），已精确还原并重跑全部验证。新 sha256：`test_sp4.c`=e85029dc…、`ppc64le.c`=b73d75fe…（复原后与轮次 694 一致）。
- [x] 阶段 4bj（轮次 714）：GCM 的 AAD 分段路径零覆盖——`grep -rn 'stream_aad' tests/` 找到 22 处，**全部一次性传入完整 AAD**；`src/aead/aead_gcm.c:257-284` 的三条分支里，「续接已缓冲半块」在单次传入下永不执行。**先证假绿**：`if (0 && off != 0u)` 后 `test_aead_gcm` 仍 8/8 绿；同一脚本的整块步长变异却报 `FAIL :108/:114/:115`。新增 `aead_gcm_aad_segmented`（9 长度 × 6 分段调度，断言与一次性 seal 的密文/tag 全等 + 可解密）。红证：M1 禁用续接分支 → `FAIL :470`；M2 禁用凑满块 hash → `FAIL :470`；M3 `% 16`→`& 0x0f` → GREEN。附带核实并保留上一轮遗留的 `fused_len` 512 对齐修复（契约见 `src/arm/gcm_ce.c:21`；M1 改回 256 对齐 → `FAIL :933/:934/:947` RED，M2 `+256` 同样 RED，M3 等价重构 GREEN）。新 sha256：`test_aead_gcm.c`=3d53ff10…、`aead_gcm.c`=07a4916d…。
- [x] 阶段 4bk（轮次 715）：OCB / CCP 的 AAD 跨调用续接零覆盖——按「同一上下文变量聚合 AAD 调用」审计五个模式，发现 CCM/EAX/OCB/CCP 的 `*_segmentation_invariance` 分段的都是 **message** 而非 AAD。跨调用专属变异（入口清 `buflen`）：CCM → RED（`:115/:120`）、EAX → RED（`:81/:86`）**已有守护**；OCB → **5/5 GREEN**、CCP → **6/6 GREEN**（免检）。新增 `aead_ocb_aad_segmented`（120 组）与 `aead_ccp_aad_segmented`（54 组）。修后变异：OCB M1 `FAIL :342`、M2 `FAIL :89`；CCP M1 `FAIL :331`、M2 `FAIL :89`；两侧 M3 等价重构均 GREEN。新 sha256：`test_aead_ocb.c`=06e6d84d…、`test_aead_ccp.c`=2b08c591…。
- [x] 阶段 4bl（轮次 716）：I7 零长度 AAD 零覆盖——先证分派矩阵无缺口（四个 `case` 交叉变异全 RED，`any_restore` 的 kind/magic 逐行删除亦 RED）。再攻 I7：删 `if (len==0u) return AEAD_OK;` 分支 → 四模式全绿，但该变异**等价**（`while (i<len)` 自然不执行）；改 `hdr.state=AAD` → 亦绿（后续真实 AAD 会重设）。改用**长度污染**才可证伪：GCM/CCM `aad_len += 16`、OCB `blocks++` 三条全 RED（`FAIL :468`）；EAX 的 `aad_len += 16` 绿（不进 MAC，等价）。新增 `aead_any_zero_length_aad_is_noop`（4 模式 × 6 切分 = 24 组）。**本轮违反第 29 条一次**（用 `git checkout` 回滚变异，已核对 sha 确认未丢 512 修复并改正）。新 sha256：`test_aead_any.c`=7953dfbf…。
- [x] 阶段 4bm（轮次 717）：update(0) 的 I7 语义缺覆盖——全仓只有 `test_aead_gcm.c:775` 一处且不比对 tag。扩展 `aead_any_zero_length_calls_are_noops`（消息分两半 + 三处 `update(NULL,0)` + tag 比对 + AAD 阶段相位探针），新增 `aead_ccp_zero_length_calls_are_noops`（CCP 有独立 API，不在 any 分派矩阵内）。红证：GCM/CCM/OCB 各 `test_aead_any` RED(:520/:490/:520)；CCP `test_aead_ccp` RED(:317/:319)。EAX 等价（`msg_len` 不进 MAC）。新 sha256：`test_aead_any.c`=6f597b22…、`test_aead_ccp.c`=1461fbcc…。
- [x] 阶段 4bn（轮次 718）：OCB final 的 out_cap 边界——`aead_ocb.c:494` 是唯一「final 容量不足即报错」的检查（其余 final 不吐字节或由 `aead_policy.c:511` 提前拦截），而文件内三处 final 调用都传大容量，该分支从未成立。新增 `aead_ocb_final_out_cap_boundary`：20 组 × `cap = 0..need-1` 逐值验证「报 BUFFER_TOO_SMALL + 输出零改写 + tag 零改写」，再以 `cap = need` 重试必须成功。红证：M1b（错误路径写入）`FAIL :360`、M2（错误路径清状态）`FAIL :371/:373/:374`、M3（off-by-one 余量）`FAIL :358/:360/:362`；M4 等价改写 GREEN。新 sha256：`test_aead_ocb.c`=0aa175f5…。
- [x] 阶段 4bo（轮次 719）：init 的声明长度上限零覆盖——改用「错误码集合差分」定位：`LENGTH_LIMIT` 在 `src/aead/` 11 个文件返回、`tests/aead/` 仅 1 个文件断言。`aead_gcm.c:195/:198` 与 `aead_ccp.c:439/:442` 检查的是声明长度参数，无需大缓冲区即可触发，补测前四条禁用变异全 GREEN（四个分支在整套测试里从未执行）。新增 `aead_gcm_declared_length_limit` / `aead_ccp_declared_length_limit`：边界含端点、`MAX+1` 拒绝（AAD 与 msg 两轴）、解密方向同构、`known==0` 时忽略声明值。红证：GCM msg `FAIL :920/:923`、GCM AAD `FAIL :917`、CCP msg `FAIL :992/:995`、CCP AAD `FAIL :989`、M-GCM-OFF-BY-ONE `FAIL :907`；等价改写 GREEN。EAX/OCB 的上限宏为 `~0`（`aead_aead.h:744,749`），64 位下不可达，属结构性边界而非缺口。新 sha256：`test_aead_gcm.c`=edbba804…、`test_aead_ccp.c`=bb2e5e81…。
- [x] 阶段 4bp（轮次 720）：`aead_max_message_bytes` 五个 case 零覆盖——8 个 case 只测了 GCM/SIV/GCM-SIV/default 四个，CCM/EAX/OCB/CCP/XCCP 五个分支从未执行（五条语义变异全 GREEN 证实）。补齐五条断言 + 遍历 `0..AEAD_MODE_COUNT-1` 的穷举扫描（非 AEAD 模式同时断言 limit==0 与 overhead==0，新增模式漏 case 会被自动抓到）。红证：M-CCM `FAIL :126`、M-EAX-SWAP `FAIL :127`、M-OCB `FAIL :128`、M-CCP `FAIL :129/:131`、M-DEFAULT `FAIL :149`；M-EQUIV 等价 GREEN。新 sha256：`test_aead_any.c`=148e4b84…。
- [ ] 阶段 4bq（待用户决定）：两处文档与实现不一致——①`AEAD_FLAG_ALLOW_COUNTER_OVERFLOW` 文档承诺在 `AEAD_ENABLE_TEST_HOOKS` 构建被接受，`src/` 0 处使用且 `aead_policy.c:479` 只接受 NONE/VERIFY_ONLY；②`docs/api/aead_aead.en.md:198/:580` 把 `COUNTER_EXHAUSTED` 列为 AEAD API 错误码，`src/aead/` 0 处返回。**修文档还是补实现需用户决定**（补实现涉及新测试钩子，风险高于本轮范围）。
- [x] 阶段 4bq（轮次 721）：三个策略函数的边界级覆盖——`aead_tag_len_valid` / `aead_tag_len_safe` / `aead_nonce_len_valid` 的 case 标签都「被走到过」，但边界没被钉住：EAX nonce 收窄成恰好 12、GCM nonce 上界降到 0xffff、nonce default 改成 1、XCCP tag 拆成 15、safe 地板 12→11 五条变异补测前**全 GREEN**；只有 fixed-mode 手臂因 SIV 一条断言而 RED。补齐 EAX/GCM 的 2^32-1 上界两侧、OCB nonce 下界、nonce default 全枚举扫描、XCCP tag 三值、safe 地板在 EAX/OCB 的 11/12 两侧、三个 fixed 模式在 16/15 两侧。红证：M1 `FAIL :147/:149/:153`、M2 `FAIL :151`、M3 `FAIL :174/:175/:176`、M4 `FAIL :81/:82/:117`、M5 `FAIL :90/:113/:115`、M6 `FAIL :100/:102`；M7 为**等价变异**（fixed 模式合法域只有 16，`>=12` 与 `==16` 在该域恒同）故 GREEN，未为其添加无意义断言。新 sha256：`test_aead_any.c`=3b4f1ee8…。
- [x] 阶段 4br（轮次 722）：`aead_ciphertext_overhead` 的直通路径只在 16 处被采样——三处断言里唯一合法的 `tag_len` 是 16，故 `return tag_len` 改成 `return 16u` 后全套测试仍绿（合法路径的样本点恰好等于硬编码答案）。拒绝路径本已有守护（删守卫 → `FAIL :191` RED）。补齐：各模式所有「合法且非 16」的 tag、每模式 ceiling 与 ceiling+1、四个 fixed 模式的 16 与非法值，以及**16 模式 × tag_len 0..20 的笛卡尔积契约遍历**。红证：M1-HARDCODE-16 `FAIL :204/:205/:206`、M2-NO-TAGVALID `FAIL :191/:219/:220`；M3-EQUIV 等价 GREEN。新 sha256：`test_aead_any.c`=8a94c0e6…。
- [x] 阶段 4bs（轮次 723）：`aead_status_str` 的 20 个 case 只有「非空且非 fallback」断言——把 `AUTH_FAILED` 的文本改成通用 `"error"` 后 15 个测试全绿，而该函数的全部价值就是区分不同错误码。补齐：①20 条字符串逐字 pin；②**全对唯一性双重循环**。红证：M1-COLLAPSE `FAIL :152`、M2-DROP-CASE `FAIL :96/:157`、M3-DUP-RARE `FAIL :113/:146`（后者专门隔离唯一性循环）；M4-EQUIV 交换 case 顺序 GREEN。因改动位于 `src/core`，按影响面跑**全量 ctest 90/90**。新 sha256：`test_core_utils.c`=4a1fb8a1…。
- [x] 阶段 4bt（轮次 724）：`aead_alg_get` 的 30 条注册项只有「字段非零」断言——五条真实变异补测前全 GREEN：两条注册项声明同一 `(cipher, mode)`（M2）、`AES-128` 行 `key_len=24`（M3）、GCM 行 `iv_len=0`（M4）、`tag_len=7`（M5）、`block_len=1`（M6）；M1 重名虽为 RED 但红在 `aead_alg_find` 回查而非重名本身。补齐：`block_len ∈ {1,16,64}`、`key_len` 与 cipher 相符（含 SIV/GCM-SIV/XTS 双倍）、AEAD 行 `iv_len`/`tag_len` 必须被对应 `*_len_valid` 接受且 `iv_len==0` 仅 SIV、全对 `(cipher,mode)` 与名字唯一性。红证：M2 `FAIL :183`（唯一性循环直接命中）、M3 `FAIL :131`、M4 `FAIL :153/:158`、M5c `FAIL :155`、M6c `FAIL :122`；M7 交换相邻行顺序 GREEN。新 sha256：`test_api_core.c`=da59ac1a…。
- [x] 阶段 4bu（轮次 725）：`aead_alg_get`/`aead_alg_find` 的错误路径不检查输出——三条变异补测前全 GREEN：越界分支 `memset(info)`、未命中 `memset(info)`、未命中时留下「最后扫描到的行」（后者最危险：调用方忽略返回码会拿到无关算法）。补齐五个失败场景的「错误码 + `info` 逐字节未变」双断言（哨兵 `cipher=mode=0x7F`）。红证：M7 `FAIL :226/:232`、M8 `FAIL :239/:244/:248`、M9 `FAIL :239/:244/:248`；M10 交换比较实参 GREEN。附带：`aead_alg_name_eq` 的四条比较逻辑变异（前缀 `&&`→`||`、不跳分隔符、去 `/`、去 `_`、不折叠大小写）均 RED 即已有守护；`'Z'→'Y'` 为 GREEN 但属**结构性不可观测**（注册名字母集 `ABCEGHILMOPRSTVXY` 无 Z）。新 sha256：`test_api_core.c`=74daa251…。
- [x] 阶段 4bv（轮次 726）：`aead_alg_info.flags` 十个能力位无人校验——这十位只在 `aead_init.c` 写入、`src/` 不读，测试只碰过 `AEAD_ALG_AEAD` 一位。四条变异补测前全 GREEN：CCM 去 `VAR_TAG`、SIV 去 `TWO_KEY`、CCP 去 `RAW_KEY`、GCM 加 `DETERMINISTIC`。补齐 7 位双向等价断言（`AEAD`/`ONE_SHOT`/`DETERMINISTIC`/`TWO_KEY`/`RAW_KEY`/`VAR_TAG`/`VAR_NONCE`，后两者按「合法长度个数 > 1」判定且限定 AEAD 模式）。红证：M1 `FAIL :228`、M2 `FAIL :194`、M3 `FAIL :198`、M5 `FAIL :190`；M6 等价展开 GREEN。**未验证**：`AEAD_ALG_SIMD`（依赖当前构建启用的后端）与 `AEAD_ALG_STREAMING` 未做断言，需先定判据。新 sha256：`test_api_core.c`=bba68cfa…。
- [x] 阶段 4bw（轮次 727）：`STREAMING` / `SIMD` 两位收尾（清轮次 726 遗留）——**判据先行**：`STREAMING` = 存在增量 API（六个 AEAD 族 + `aead_xts_update`/`aead_cmac_update`/`aead_stream_init` 覆盖的 ECB/CBC/CFB/OFB/CTR；SIV 与 GCM-SIV 全无）；`SIMD` 是后端属性而非 `(cipher,mode)` 属性，注册表 30 行**从未设置**。四条变异补测前全 GREEN：SIV 加 STREAMING、GCM 去 STREAMING、GCM 加 SIMD、CBC 去 STREAMING。补齐 `STREAMING` 双向等价 + `SIMD` 恒 0 断言。红证：M1/M2/M4 `FAIL :226`、M3 `FAIL :241`；M5 等价展开 GREEN。**未验证**：`SIMD` 的真值（后端能力）不属注册表职责；`STREAMING` 谓词是手工列举模式集，新增模式须同步。新 sha256：`test_api_core.c`=83146599…。
- [x] 阶段 4bx（轮次 728）：**发现并修复真实实现缺陷**——`aead_ct_is_zero_u32`（`src/core/aead_internal.h:211`）原公式 `(v-1u)>>31&1u` 在 `v ≥ 0x80000001` 时误报「零」（采样 3,145,728 值错 2,097,151），违反注释契约。三个调用点（`aead_core.c:117` `aead_tag_equal`、`aead_internal.h:217` `aead_ct_eq_u8`、`aead_stream.c:295` `stream_pad_ok`）实参最大 0xFF 故**当前不可达**，但契约已破。修复为 `((v | (0u - v)) >> 31) ^ 1u`。同时补齐 `aead_inc_be32`/`aead_inc_be64` 的进位返回值（补齐前两条变异全 GREEN）与四种字节序往返。红证：M4 旧公式 `FAIL :256/:261`、M1 `FAIL :241`、M2 `FAIL :227`；M5 三元等价 GREEN。附带：新增的 `aead_internal.h` 备份与 `pre-w623-mut` 逐字节相同，证明缺陷早于 w623 存在；已删除重复备份使 MANIFEST 回 CLEAN。新 sha256：`aead_internal.h`=f7ec50d3…、`test_core_utils.c`=2fdcc069…。
- [x] 阶段 4by（轮次 729）：`aead_hdr_valid` / `aead_hdr_init` 从**零直接覆盖**补到强覆盖。二者是所有公开入口的上下文闸门（44 个调用点），测试中此前出现 **0 次**。新增 `core_ctx_header_init_and_valid`：init 十字段 pin、19×19 kind 交叉乘积防 magic 别名、三条 AND（magic/abi/kind）各自独立拒绝、NULL 双 kind、全零与全 FF 存储全拒、state 字节刻意不参与 validity（锁住「相位错≠上下文损坏」）。**11 条变异全 RED**（丢任一 AND 项、NULL 放行、init 的 magic/state/kind/reserved/flags/key_len/rounds 任一项写错）。新 sha256：`test_core_utils.c`=9a226f0f…
- [x] 阶段 4bz（轮次 730）：**第二个真实实现缺陷**——poison 测试后端在 GCM/CCM/EAX/OCB 上完全失效。`aead_cpu.h` 明文承诺「force poison 后首次调用必须观察到 `AEAD_ERR_INTERNAL`」，实测四个 seal 全部返回 `AEAD_OK`。根因：这四模式通过 `aead_cipher_ref_init_raw()`（`src/aead/aead_common.c:175`）拿内核表，而它直接 `aead_ops_for(backend)`；poison id(255) 在 `[0, BACKEND_COUNT)` 之外，`aead_ops_for()` 对该值静默返回 SOFT 表，于是"成功"而非崩溃。修复：在该函数加统一闸门（一处覆盖全部四个模式）。附带：`aead_poison_check()` 是零调用死代码，9 处调用点各自手写同一判定（C6），本轮未删。先证缺口：把 predicate 改成恒 0 后全量 GREEN。红证 `FAIL :675/:677/:679/:681/:738`；变异 Q1/Q2/Q3/Q4 全 RED。新 sha256：`aead_common.c`=65d0a340…、`test_api_core.c`=c2a9ee23…
- [x] 阶段 4ca（轮次 731）：W730 同型扫尾——GHASH 全家族在 poison 下仍可用。把 `aead_ops_for()` 的 18 个调用点逐一核对闸门（9 有 / **12 无**），GHASH 家族实测可达：armed 后 `aead_ghash_init` 与 `aead_ghash_update` 均返回 **0**。根因同 W730：`aead_ghash_init` 用 `aead_backend_best()`（只答「本机最快」，不查 arm 状态）而非 `aead_backend_resolve()`。修复：init 与一次性 `aead_ghash()` 的 latch 改为 poison-aware，`update`/`update_strict`/`final`/一次性各加显式闸门；未改 `aead_backend_best()` 本身（`aead_init.c:55` 的特性上报需要真实答案）。**R4 首轮 GREEN**（只删 `update_strict` 闸门时测试仍全绿）证明我写的补测本身是假测试，补 `update_strict` 与非法长度 `17u` 断言后转 RED。六条变异 R1-R6 全 RED。新 sha256：`aead_mac_api.c`=422daa8a…、`test_api_core.c`=323c4dd8…
- [x] 阶段 4cb（轮次 732）：`aead_stream.c` 5 处无闸门调用点定性——**隐式保护，非无保护**。armed 时 `stream_init_encrypt(CTR/CBC)` 返回 -7，拒绝点是 `aead_backend_has_table(poison=255)==0`（`aead_dispatch.c:519`），在 `aead_ops_for()` 之前。补测把这条隐式防线钉住（两模式非 OK + 失败后上下文为 `CTX_KIND_FREE`），变异 R7（删该检查）RED 且一次命中三条断言。附带取证：把合法上下文 header 的 backend 字节改成 0xFF 后 `aead_stream_update` 返回 0——证明那 5 处确实无闸门，只是正常 API 无法构造该状态。**自报探针 bug**：首版在同一 printf 实参列表里既调 `key_init` 又读 `key_backend`，实参求值顺序未定义导致打印 `backend=0`，差点误判为「armed 时 latch 了 AUTO」。新 sha256：`test_api_core.c`=f50e276f…
- [x] 阶段 4cc（轮次 733）：poison 闸门「可观察性」缺口——W730/W731 新增的 5 处闸门全部漏 `aead_backend_note_use()`，实测 7 条路径的 `counts[AEAD_BACKEND_AUTO]` delta 全为 0，违反 `aead_cpu.h:158`「every kernel increments its counter」与 `CONTRACT_NOTES.md:163`「让测试能观察到 poison 命中」。库里原有闸门（block/cmac/chacha20/poly1305/xts 共 7 处）都带 note_use，我照抄了拒绝没照抄计数。修复 5 处 + 补 6 条计数断言；变异 S1/S2/S3/S3b/S4 全 RED。**S3b 首轮 GREEN**（三处 GHASH 闸门文本相同，只断言了 update），补齐 final/update_strict 后转 RED——这是同型错误第 2 次（W731 R4 是第 1 次）。新 sha256：`aead_common.c`=2ee384c8…、`aead_mac_api.c`=4051e03b…、`test_api_core.c`=fd67fadc…
- [ ] 阶段 4cd（待用户裁决）：`aead_cpu.h:160` 写「must observe AEAD_ERR_INTERNAL on the **first** call」，但 armed 后 `aead_key_init` 返回 `AEAD_OK` 并 latch 255（首次调用成功，失败推迟到下一个入口）。属「latch 后延迟失败」设计，但与文档措辞冲突。两个选项：①改文档为「the next operation that dispatches fails」；②改 `key_init` 在 armed 时直接拒绝。需用户选择，因为 ①会削弱钩子的自证力、②会让现有 4 条测试的前提（armed 后能拿到 poisoned 上下文）失效。
- [x] 阶段 4ce（轮次 734）：`aead_backend_selftest` 返回码与文档不符——id 7..12（本构建 compiled=0）全部返回 `BACKEND_UNAVAILABLE`，而 `aead_cpu.h:171` 与两份 `docs/api/aead_cpu.*.md` 都写 `NOT_SUPPORTED`。根因：`aead_core.c` 的 `default` 分支先查 `available()`（它答的是 CPU feature bits，未编入后端同样为 0），于是 `NOT_SUPPORTED` 成死代码。修复：把 `compiled()` 提到 `available()` 之前。补测删掉了钉住缺陷的旧断言 `(aead_backend)99 == UNAVAILABLE`，改为「遍历 id 0..COUNT+2、期望值由 compiled/available 推导」。变异 U1（回退）RED、U3（AUTO 放行）RED、**V1（破坏 SOFT AES 内核）RED**——后者证明自检真能捕获「broken CPU/miscompiled backend」；U2/U4 为等价变异。新 sha256：`aead_core.c`=48bc7ca3…、`test_core_utils.c`=523dc18d…
- [x] 阶段 4cf（轮次 735）：换维度审计「文档 Returns/Errors 表 vs 实现返回码」，补上 20 多个 `check-doc-*` 门禁的空白（它们只查签名/参数/枚举/结构体/宏值，不查错误码语义）。正向（文档码是否在 src/tests 出现）与逆向（`Errors|none` 的函数是否真会返回错误）都零缺口；双向差集得 27 候选，**25 个是引用式措辞造成的误报**（as above / the same as / plus backend errors）。真缺陷 2 个：A) `aead_backend_force` 文档承诺越界 id → `INVALID_ARG`，实现 0 处该码、一律返回 `BACKEND_UNAVAILABLE`（`aead_cpu.c` switch 只有 default，且只问编入+可用）；B) `aead_backend_selftest` 三处描述漏 `INVALID_ARG`（AUTO 走该码）。修 A（switch 前加 `(unsigned)backend >= COUNT` 闸门，不用 `< AUTO` 以免无符号 `-Wtype-limits`）、修 B（头注释 + en/zh 表）。变异 M1（删闸门）/M2（改成 UNAVAILABLE）/M3（`>=`→`>`）全 RED。新 sha256：`aead_cpu.c`=aab0c079…
- [x] 阶段 4cg（轮次 736）：C9 同型排查「用户标识符 → `aead_status`」的全部入口，全仓只有 `aead_backend_force`（上轮修）与 `aead_backend_from_name`（本轮）。后者对未知名字返回 `INVALID_ARG`，而 en/zh 两张表（`aead_cpu.en.md:168`/`.zh.md:166`）与同族 `aead_alg_find`（`aead_init.c:313`）都返回 `NOT_SUPPORTED`；已修 `aead_cpu.c:725`。旧测试 `:692` 钉住了缺陷（第 3 次出现该模式）。补 5 条断言；**首版「输出不被改写」是假测试**（哨兵用 AUTO，与变异写入值相同 → N3 GREEN），改用非 AUTO/SOFT 哨兵后 N3 RED。变异 N1/N2/N3/N4 全 RED。新 sha256：`aead_cpu.c`=4b3c3964…、`test_core_utils.c`=ff5bba94…
- [x] 阶段 4ch（轮次 737）：后端名字表覆盖缺口——`aead_backend_name()` 实现 13 个 case，测试只遍历 8 个（`auto`…`arm-ce`），id 8..12 的 round-trip 与别名解析**零覆盖**。危害是诊断日志：`aead_dispatch.c:643` 用该函数打印后端名，拼写错/漏 case 会静默变 `"unknown"`，在 x86 上永远测不到（那五个后端 `compiled=0`）。补测：13 项 round-trip + `sizeof(names)==AEAD_BACKEND_COUNT` + 名字两两不同 + 无一项叫 `"unknown"` + 8 个别名映射。变异 P1–P5 全 RED。新 sha256：`test_core_utils.c`=d89aa2d0…
- [x] 阶段 4ci（轮次 738）：枚举→字符串表的**断言强度**审计（清掉 737 的未验证项）。强判据 = `case X: return "literal"` 的字面量是否在 tests/ 里被 strcmp 比对。结果：2 个真实缺口——①`aead_extra_name` 8 分支只有 fallback 被比对，7 个真实算法名全部只作为 `AEAD_CHECK_MSG` 的消息参数出现（20 处，从不进入断言）；②`aead_mode_name` 的 `"SIV"` 字面量零出现。补测：extra 加「枚举完整 + 两两不同 + 无首尾空白 + 越界为 fallback」，mode 补 12 条字面量。**刻意不硬编码** extra 的 7 个拼写——文档只承诺「never NULL, static storage」，硬编码未文档化细节会制造假契约。变异 Q1–Q4 RED；**Q5（尾部空格）首轮 GREEN** → 补「无空白」断言后 RED。新 sha256：`test_aead_extra.c`=d8dc49ae…、`test_core_utils.c`=abaf27e6…
- [x] 阶段 4cj（轮次 739）：`aead_digest_name` 是表驱动（`digest_api.c:43`），738 的 `case` 脚本对它返回 0 分支而跳过。强判据重扫后发现**三处文档缺陷**：①算法表漏 `AEAD_DIGEST_SM3`（枚举与实现表都有）②同表底部「17 algorithms」实为 18 ③`Returns` 行声称「Never NULL」并列完整名单，却漏 `"SM3"` 与 `"Ascon-Hash256"` 两个实现真的会返回的拼写。根因：文档算法表 / 文档名称列表 / 实现名字表是**三份独立清单**，`check-doc-enums.py` 只校验代码块里的 typedef，不校验 Markdown 表格。修 en/zh 三处 + 新增 19 项全枚举测试（strcmp 字面量 + 顺序即枚举值 + 两两不同）。变异 R1–R5 全 RED。未验证：没有增量门禁防止再次分叉。
- [ ] 阶段 5（阻塞）：s390x CPACF 真机执行与真机性能收益未验证；需真 s390x 硬件。验证方法：在 z13+ 真机跑 `test_sp4_kat`，并用 `s390x_cpacf_available()` 确认返回 1。**剩余未验证项**：①s390x probe 的"真实 KM 与 portable 差分"分支在 qemu 下不可达；②各平台真机性能收益未测量；③qemu `Loongson-3A4000` 模型与真 Loongson 3A4000 硅片的 MSA 行为差异；④mips64 真实 SIGILL（非注入）的并发路径；⑤s390x AES-192/256 的 KMCTR `fc` 变体。

## 待办

**诚实边界（长期，轮次 588 按实测重分类；轮次 740 恢复）**：本块在轮次 628 的记忆压缩中丢失，`scripts/audit_delivery_gaps.py` 的两条断言（`:189` / `:193`）因此长期失败。轮次 740 复核三个桶在 `src/` 中的事实仍然成立（`grep 'fsync|O_DIRECT|fwrite'` 与 `grep 'quorum|consensus'` 在 `src/`+`include/` 均零命中），故原样恢复。

- **真受限（需真硬件/真工具链）**：真硅片 R12/TVLA-perf（qemu 不建模硅片）、
  真机 MTE、MSVC ARM64 交叉（本机 `HostArm64\arm64\` 仅 ASan DLL，无 cl/link）；
  另含 s390x CPACF / Loongson-3A4000 MSA / riscv64 RVV `vlen` / s390x VX 的真机执行与性能收益。
- **结构性不适用（库内零对应原语，非"待验证"）**：真物理盘掉电（`src/`+
  `include/` 的 fopen/fwrite/fsync/O_DIRECT 命中 0）、多节点 L2-L4
  （quorum/leader/consensus 命中 0）。
- **已实测通过，不再是环境限制**：ASan+UBSan 88/88（轮 575）、TSan 88/88
  （轮 582）、MSVC x64（轮 576）；轮次 740 起 `scripts/build-all.sh` 的 `--sanitize`
  阶段常态覆盖 sanitizer 组合。
- **代理口径**：qemu 模拟非真硅片——其上的计时/内存安全结论一律不外推到真机。

- [x] 阶段 4ck（轮次 740）：新增 `scripts/check-doc-enum-tables.py`（SP314）并接入 `check-doc-gates.sh`（17→18 门），校验 docs/api 里 **42 张** Markdown 常量表的四条规则（常量真实存在 / 枚举完整列举 / 省略记法豁免 / en-zh 一致）。首版有 8 处误报（不认识 `_X4`、`…`、哨兵省略），修正后 PASS；变异 T1（删 739 补的 SM3 行）精确复现该缺陷 RED，T2/T3/T4 亦 RED。**附带修复旧回归**：`plan.md` 的「诚实边界（长期）」三桶块在轮次 628 压缩中丢失，已按备份取证并复核事实后恢复，`audit_delivery_gaps.py` 从 2 FAIL → **0 FAIL**。未验证：混装表（一张表横跨两个枚举）只检查第一个。
- [x] 阶段 4cl（轮次 741）：修掉 740 门禁的「混装表只查第一个枚举」漏洞（`break` → 收集全部命中枚举）。当前文档横跨多枚举的表为 0 张，故用**对照实验**证明必要性：向 en+zh 同时注入同一张混装表（`aead_pq_kem` 完整 + `aead_ecc_curve` 只列 X25519），使 en/zh 一致性规则失效、只剩完整性规则——新逻辑 **RED**（`:32`/`:30` 各报缺 X448/P256/P384），旧逻辑 **GREEN**（`PASS -- 46 tables`）。首次对照因只改 en 而被规则 4 污染，已修正。新 sha256：`check-doc-enum-tables.py`=cc369495…
- [x] 阶段 4cm（轮次 742）：`tests/arm/RECOVERED_TESTS.md` 记录的「真实缺口 #1：`aead_xts_ce_bulk` 无真实测试」**已过期**——`test_xts_backend_parity.c:44` 自 SP157 起已含 `AEAD_BACKEND_NEON`。用 qemu-aarch64 实跑取证并做四组毒化：X1（破坏 tweak 的 0x87 归约）RED、X3（kernel 真 no-op）RED、X4（只关尾部循环）RED、X2（只关 8-lane 主循环）**GREEN 是正确行为**（尾部循环逐块兜底），由 X4 反证。已更正档案。未验证：aarch64 其余内核（GCM/CTR/SVE2 SHA-256）未做同类毒化。
- [x] 阶段 4cn（轮次 743）：发现并补上 ARM 专属测试的覆盖盲区——`aead_gcm_ce_fused` 只在 `nbytes >= 512` 时被 `aead_gcm.c:383` 调用，而 `kat_gcm.h` 的 18 条向量最长 64 字节、`DIFF_MAX` 仅 256，故 `test_arm_kat_diff` 的「15 vectors compared」从未触及融合内核（毒化该内核仍 GREEN）。全仓仅 `test_aead_backend_parity` 覆盖它（含 512/1024/16384）。补 `arm_kat_diff_gcm_bulk`（10 个 512..16385 尺寸，NEON vs SOFT 逐字节 + open 往返），毒化 H1 由 GREEN 变 **RED**（`:402`/`:404`/`:407`）。未验证：`sm4_ce`/`poly1305_neon`/`chacha20_neon`/`ghash_pmull` 仍未毒化。
- [x] 阶段 4co（轮次 744）：确认 `aead_neon_ops.poly1305` 在发布构建中**零调用者**——`aead_poly1305()`/`init`/`update`/`final` 全走 SOFT 硬编码，ChaCha20-Poly1305 用自己的增量状态，`ops->poly1305` 只被 SP4 自检读而 SP4 在 x86/aarch64 不编译，`aead_arm_selftest()` 也不查它。修正 `aead_ccp.c` 中「reachable for the one-shot Poly1305 API」的虚假注释。补 `arm_kernel_poly1305_matches_soft`（21 长度差分 + RFC 8439 §2.5.2 绝对向量），P1（tag XOR）与 P2（r clamp 掩码）双红证。GHASH 经 C3 证明已充分覆盖（4 处 RED）；ChaCha20 经 C1 证明已覆盖。未验证：sm4/aria/camellia/seed/sha*_ce 未毒化。
- [x] 阶段 4cp（轮次 745）：aarch64 剩余内核毒化清点。SM4/ARIA/Camellia/SEED 四块密码经变异证明**已有干净覆盖**（各自 KAT 断言 RED）；SHA-256 亦已覆盖（三处 RED）。**真缺口：SHA-1**——`aead_md_blocks` 仅在 `len >= 64` 时调用，而 `digest_sha1_fips180` 最长向量 56 字节，唯一的 1MB 用例 `digest_million_a` 对 SHA-1 只断言输出长度不校验值，故 `aead_sha1_ce_blocks` 全文零校验。补 FIPS 180-2 百万 a 期望值 `34aa973c…`（Python hashlib 独立核算），H1c 变异由 GREEN 变 RED（`:263`）。未验证：`sha512_ce.c` 未单独毒化。
- [x] 阶段 4cq（轮次 746）：SHA-512 内核经毒化证明已覆盖（`digest_kat:41` + `digest_tiers:129/133` RED）。SVE2 侧查出两层缺陷：①`test_arm_sve2_chacha20.c` 引用了已不存在的 `aead_chacha20_xor_arm`，**从未编译、从未注册**（360 行三个进程负控零执行）；②`aead_arm_sve2_chacha20_group_bytes()` 的注释承诺「一个 SVE 块组 = svcntw()*64」，而内核是**纯标量**（该函数体 0 条 SVE 指令），契约描述的是不存在的实现。修法：删 4 个死符号用例保留 3 个、改写头注释两处、接入 CMake。V1/V3 变异均使 `:223` RED 而 `test_api_chacha20` GREEN。未验证：真 SVE2 硬件；s390x `test_be_kat.c` 未实跑。
- [x] 阶段 4cr（轮次 747）：公开 API 覆盖清点三轮均零缺口（473 个 `AEAD_API` 全被提及；97 个已注册测试源里零调用者 0 个）。真缺陷在断言强度：`test_digest_dispatch.c` 的 `digest_dispatch_forced_safe` 用 `n == (out_bytes!=0 ? out_bytes : n)`，对 SHAKE128/SHAKE256 化简成 `n == n` 恒真，两个 XOF 的输出长度从未被校验。改为显式区分定长（必须等于 out_bytes）与 XOF（必须等于 out_cap）。变异 `*out_len = out_cap-1` 在新断言下 `:173` RED、旧断言下 GREEN，对照证明必要。未验证：`aead_xof_squeeze` 超长输出长度未单独断言。
- [x] 阶段 4cs（轮次 748）：转去审 `aead_common.h` 的 11 条设计不变式。19 个错误码覆盖零缺口；**I2（上下文可 memcpy 到新地址继续用）是缺口**——只有 `aead_aria_key` 与 digest 有搬移测试，四个流式上下文（GCM/CCM/EAX/OCB）从未被搬移过。取证布局无指针后补 `aead_any_stream_survives_relocation`（4 模式 × 3 搬移点 = 12 组，搬移后把源对象清零再继续）。变异「任何 init 缓存自身地址」→ 新测试 RED（`:1147`/`:1155`/`:1159`/`:1160`），同变异下原 6 个用例全 OK，对照证明唯一观察者。未验证：I1/I3/I8 未逐条建测。
- [x] 阶段 4ct（轮次 749）：I1 审计。密码学核心八个目录零分配，但**可选 `src/net` 有 13 处 `calloc/free`**（`AEAD_BUILD_ASIO` 默认 OFF，不在默认 libaead 里），而 I1 原文写「No allocation **anywhere**」——文档与实现冲突。三处措辞收窄为「密码学核心不分配」并显式点出 net 例外。新增 `scripts/check-no-allocation.py` 门禁（18→19 门），M1/M2 注入分配均 RED，C1 对照确认 net 豁免精确。未验证：I3/I8 未建测。
- [x] 阶段 4cu（轮次 750）：I3/I8 经复核**都已有守护**（I3 靠 `src/modes/*.c` 的 `AEAD_STATIC_ASSERT` 编译期钉死尺寸与偏移 + `aead.h:238-254` 的 16 条 C++ `static_assert`；I8 靠 `tests/aead/test_thread_safety.c` 真 pthread + TSan）。8 个「未被引用的 MAX 常量」全部有语义等价检查。真缺口是 `scripts/check-doc-snippets.sh`（11 个文档片段编译）**不在门禁数组里**，只被 `build-all.sh` 单独调用——改 API 忘改文档示例日常发现不了。接入后 19→20 门；变异改错片段函数名 → `snippet_c_quickstart.c:29` RED。未验证：`--run` 执行模式仍不入门禁。
- [x] 阶段 4cv（轮次 751）：脚本引用关系普查（76 个脚本，3 个零引用全为按需工具：两个历史审计临时脚本 + `oracle-selfcheck.sh`，后者 `FAIL=0` 可跑但只验 oracle 工具本身，产品对 OpenSSL 差分已有 3 个 ctest）。**真缺口**：`check-doc-snippets.sh` 默认只编译，门禁从不传 `--run`，故「编译通过但运行失败」的文档示例无人发现。门禁增加 `--run` 分支，实测 `compiled=11 run=9`。变异把 `if (st != AEAD_OK)` 反转 → 编译通过、`RUN FAIL`、门禁 RED。未验证：`build/wsl-release-native` 新鲜度。
- [x] 阶段 4cw（轮次 752）：751 让门禁真执行文档示例，但 `check-doc-snippets.sh:120-129` 直接执行二进制、无时限，`build-all.sh:152-174` 的 `run_stage` 也无 timeout。取证：向 `snippet_backends.c` 植入 `for (;;) {}`，整个门禁 `rc=124` 挂死。修复：新增 `--run-timeout`（默认 60，非法值 exit 2），区分 124 与其他 rc，门禁传 `--run --run-timeout 60`。**自捕**：首版 `timeout ...; rc=$?` 在 `set -e` 下被 124 打死，`rc=$?` 是死代码，F1 的「RED」是假象；改为 `rc=0; timeout ... || rc=$?` 后 F3 得 `rc=1`+`timed out after 2s`+后续 8 片段跑完。未验证：`build/wsl-release-native` 新鲜度；`--run-timeout` 未在 build-all 全流程实跑（只单跑门禁）。
- [x] 阶段 4cx（轮次 753）：门禁「空真」审计。20 个门禁无一个有零项守卫，逐个查「当前是否已在空跑」，抓到两个：①`check-doc-structs.py:51` 用扁平 `os.listdir(docs)`，只看得到 `README.en.md`（0 个 struct），真实的 16 个 struct 全在 `docs/api/` 等子目录——门禁长期报 `PASS -- 0 struct`。改 `os.walk` + `MIN_STRUCTS=1` 守卫后 `checked: 16`；变异 S1/S2/S3 各 RED，S4（抬高地板）RED 证明守卫是活代码。②`check-doc-args.py` 三层缺陷：扁平扫描（注释却写 recursive）、dispatcher 正则吞掉嵌套 case 导致 `accepts_unknown` 被覆盖成 True（`build-wsl.sh` 对任意参数放行）、参数正则用 `\s` 跨行吞掉下一条命令、`--flag VALUE` 的取值当位置参数、`*)` 反驳判定只看同一行（`perf-floor-gate.sh` 的 `die_usage` 在下一行）。修后 31 个参数全查；对照 A4 证明旧门禁对 `docs/guide/` 完全瞎（旧 PASS / 新 FAIL）。未验证：其余 18 个门禁的零项守卫未补。
- [x] 阶段 4cy（轮次 754）：查「报告声称已修、代码里没有」。`check-doc-commands.py` 有 **SP274**（`--target` 静默跳过）与 **SP294**（递归扫描）两份报告声称修复，实际代码两处都未改，实现只躺在 `.opencode/recovered/files/`。修复：`os.walk` 递归（可检查项 16/5/4→39/8/10）、`known_targets()` 返回 `(names, configured)` 且未配置时 FAIL、占位符过滤、门禁自输出过滤；变异 M1–M6 全符合预期，四改动全回退的对照证明旧版 `PASS`/新版 `FAIL`。`check-doc-values.py` 同为扁平扫描（6 vs 332 文件）+ 数字守卫正则 `|` 未加括号（4 个假阳性）；SP303 声称三 gate 已 import `docgate_common`，实测零个导入——已全部切换，身份检查 `same_object=True`×3。**本轮最重要发现**：变异 M7 把共享扫描改回 `listdir`，三个门禁**全部仍 PASS** 仅计数悄悄下降 → 加 `MIN_NESTED=1` 守卫后 M7 全 RED、M8（raise）全 loud。未验证：其余 SP 报告与代码的一致性未全量核对。
- [x] 阶段 4cz（轮次 755）：量化「空语料 PASS」的覆盖面。夹具法（`ROOT` 指向空目录树 + `documented_files` 直接 exit）测得 **14/18 个门禁在空语料上 rc=0**，说明这是批量默认行为而非个别疏漏。逐门禁补零项守卫后复测 **18/18「真语料 PASS + 空语料 FAIL」**。**自捕四条**：①凭印象写的 `rows`/`decl_count`/`nstructs`/`table_count`/`compared` 五个变量全不存在 → 五个门禁 `NameError` 崩溃，而崩溃同样返回非零，**在只看退出码的夹具测试里会被误判成「守卫生效」**，必须核真实变量名（`decl_total`/`structs_total`/`n`/新增 `compared`）；②`check-doc-orphans.py` 的正确状态就是 0 孤儿，守卫须改守宏总数 `hdr`；③两处守卫插在 `main()` 内却写成 0 缩进 → `IndentationError`；④`check-doc-macro-usage.py` 是纯报告门禁，仍须守「宏扫描是否工作」。未验证：夹具只测「整体清空」，「部分清空」未取证。
- [x] 阶段 4da（轮次 756）：补上 755 明确留下的未验证项——「部分清空」语料。三场景夹具（`w756_partial2.py`）显示 `include/` 缺失时 **12 个门禁 CRASH（FileNotFoundError）而非判决**。补 `os.path.isdir` 守卫后 CRASH 归零。**真缺陷**：`check-doc-api-comments.py` / `check-doc-field-comments.py` 的 docs 覆盖分支是死代码——473 个声明全部有头注释，故「无头注释时才查 docs」这条分支从未执行，`docs/` 缺失对结果零影响；加 `if not doc_text: FAIL` 显式守卫。**自捕**：①两处守卫重复插入且缩进错误 → `IndentationError`（第四次「崩溃冒充 RED」）；②`w756_sanity.py` 的 allowed 清单按门禁名手写，把只读 `include/` 的 `check-doc-enum-comments.py` 误判为违规；③对同一现象两次先下结论后取证（「方向反了」→「死代码」→ 第三次才 grep 出真因）；④收尾时 `w729_decl.py` 用 ORPHAN 快照整体覆盖声明块，抹掉 226 行历史声明（D4 快照覆盖累计数据），已改为 merge 并做探针验证。全量：x86 零警告 + ctest **90/90**；aarch64 零警告 + ctest **82/82**（807 秒）；20 doc gates PASS + skip-recording PASS；audit **39/0**；MANIFEST **CLEAN 1014**；anchor **GREEN**；空语料 PASS 门禁 **0**；部分清空 CRASH **0**；30 脚本 py_compile 全过。未验证：`include removed` 场景下仍 PASS 的门禁未做代码级输入映射审计；`check-doc-signatures.py` 第二处 `listdir` 守卫未做定向变异。

- [x] 阶段 4db（轮次 757）：清掉 756 的两个未验证项。①**输入映射审计**：正则提取 18 个门禁的路径字面量，发现 756 手写 allowed 清单三处错误——`check-doc-commands.py` 还读 `build/`、`check-doc-macro-usage.py` 是纯报告门禁、`check-doc-enum-comments.py` 只读 `include/`。②**发现 756 夹具实质缺陷**：`build()` 对 `scripts/` 只 `os.makedirs` 不拷贝，导致 args/values/commands 三个门禁在每个场景都因无关原因失败，断言从未执行；重建为 `w757_sanity.py`（复制 `.sh` + symlink `build/`），三场景 `crash=0`、判决与映射 18/18 一致。③**真缺口**：`check-doc-macro-usage.py` 的 `os.path.isdir` 守卫对空目录无效——`src/` 存在但为空时 `rc=0 PASS`（扫描 573 文件却零源码）。改为「必需根目录必须贡献文件」，M1 变异移除后空 `src/` 恢复 `rc=0`，证明是活代码。**自捕**：必需清单两次误伤真语料（`include` 不在 walk 范围、`bench/` 本就是空目录）。④**变异测试**：`check-doc-signatures.py` 两处 `isdir` 守卫逐一处移除，M1 → 未捕获崩溃、M2 → 未捕获 `FileNotFoundError`，均为活代码；**自捕**：首版删块用字符串 index 导致 Traceback 被判 `crash=False`，改为按结构边界裁剪 + 打印 stderr。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS + skip-recording PASS；audit **39/0**；MANIFEST **CLEAN 1015**；anchor **GREEN**；空根目录静默 PASS **0**。未验证：`bench/` 若将来放入源码需重评 `required` 清单；真硬件复验仍待用户决定。

- [x] 阶段 4dc（轮次 758）：补齐 20 个门禁中漏掉的 2 个 shell 门禁。登录 `check-doc-gates.sh:13-33` 核对数组共 20 项，而 755/756/757 三轮都只按 `*.py` 枚举了 18 个。实测：空 `docs/snippets/` 时 `check-doc-snippets.sh` 打印 `compiled=0 failed=0` 后 **rc=0 PASS**（同型「空语料静默通过」）；空 `include/aead/` 时 `check-header-self-containment.sh` 虽 rc=1，但原因是 bash 未展开 glob 被当成头文件（`headers: 1, failing: 3`），是「崩溃冒充 RED」第五次出现。修复：前者加 `pass==0` 判定 + `RESULT: PASS` 行；后者改 `shopt -s nullglob` + 数组 + `total==0` 判定。**自捕**：①`[ ! -e include/aead/*.h ]` 在真语料下展开成 29 参数报 `too many arguments`；②测试脚本用 `cmd | tail; echo rc=$?` 取到 tail 的退出码，把 FAIL 显示成 rc=0。**变异测试**：M1/M2 分别移除两处守卫 → 空语料均恢复 `rc=0 PASS`，证明为活代码。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN 1021**；anchor **GREEN**。未验证：`check-header-self-containment.sh` 的 `OUT` 目录为空场景未单独测试（每轮 rm -rf 后重建，不影响判决）。

- [x] 阶段 4dd（轮次 759）：审计「崩溃 vs 判决」判据本身的盲区。①**定量 1**：20 个门禁里 3 个通过时不打印 `RESULT:`（`check-doc-signatures` / `check-doc-macro-usage` / `check-no-allocation`），已补齐。②**定量 2（真缺陷）**：`check-doc-args` / `values` / `commands` **失败时 stdout 完全为空**——根因是共享的 `docgate_common.documented_files()` 用 `sys.exit(str)`（只写 stderr）。改为 `print('RESULT: FAIL -- ...')` + `sys.exit(1)`，三个消费者同时获得判决行。③**注册表双向审计**：`check-doc-gates.sh` 20 项全存在、`add_test()` 96 处零缺失、`build-all.sh` 30 引用零缺失；另 11 个非门禁 `check-*` 中仅 `check-missing.sh` 零引用（自称临时审计助手）。**自捕**：夹具漏拷 `docgate_common.py` 导致三者在空语料下 `ModuleNotFoundError`，被误判为「无判决行」——夹具缺陷伪装成被测缺陷，同型第三次。**变异测试**：把修复改回 `sys.exit(message)` → 三者判决行全部消失，恢复后全部回归。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS + skip-recording PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：`check-missing.sh` 的按需工具定位未与用户确认；其余 10 个非门禁 `check-*` 只验证了「被引用」，未验证引用发生在 CI 哪一步。

- [x] 阶段 4de（轮次 760）：清掉 759 的未验证项并审构建新鲜度。①**调用方式分类**：7 个非门禁 `check-*` 由 `build-all.sh` 的 `run_stage` 真实执行，1 个仅 CMake 注释说明（cxx-overhead，按需基准），2 个零执行且均自称临时/已取代（`check-missing.sh`、`check-doc-pair-consistency.sh`）——无遗漏。②**后缀/shebang**：31 个脚本仅 1 处 `.sh`+python3，已确认无以 bash 调用它。③**构建新鲜度**：`build/`（ctest 用）与 `build/wsl-release-aarch64` 均 **FRESH**；`build/wsl-release-native` **STALE**（旧 20 小时、字节不同、text 段差 66 字节）。④**对照实验**：同一组 snippets 用例对新鲜/过期归档判决完全相同（11 编译 / 9 运行 / rc=0），符号 473/473 完整——过期库当前不改变结论。⑤**根因**：`build-all.sh:219` 先建 native、`:558` 才跑 snippets，全流程保证新鲜；单跑门禁才撞上。⑥**修复**：`check-doc-snippets.sh` 加 `find -newer` 新鲜度探测，陈旧时向 stderr 打 3 行警告（选警告非失败，因 `build-all` 已保证）。**自捕**：用 `tail -6` 验证警告，前置警告被截掉误判「未生效」，改 `grep -c` 得 3。**变异测试**：移除警告块 → 0 行；恢复 → 3 行。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：`build/wsl-release-native` 未重建（保持 STALE 作为活证据）；`perf-floor-gate.sh` 同样默认该目录，未测其敏感度。

- [x] 阶段 4df（轮次 761）：清掉 760 的未验证项——`perf-floor-gate.sh` 对过期库的敏感度。①**取证**：该脚本的 `cmake --build` 只在 EXIT trap 恢复（`:113`）、负控阶段（`:550/:553`）与 usage 文本（`:1640`）出现；**Phase 1 的 ctest（`:661/:664`）直接跑既有二进制**，且 `grep -cE 'newer|mtime|stale'` = 0，完全无陈旧检测。②该脚本不在 20 门禁、不在 `build-all` stage，属按需性能门禁（`check-tree-coverage.sh:600` 明确排除）。③**修复**：加与 snippets 同形的陈旧警告，判据取最新对象文件。**自捕 1**：首版用 `CMakeCache.txt` 做基准，新鲜的 `build/` 也误报 3 条——实测缓存 11-22 而产物 12-01，差 9 天；改 `find *.o | xargs ls -t | head -1` 后 `build/` = 0 条。④**验证**：陈旧树 3 条、新鲜树 0 条。⑤**变异测试**：移除警告块 → 0；恢复 → 3。**自捕 2**：本次备份与 11-23 的既有备份 sha256 完全相同（文件未变），造成 `duplicates=1 MANIFEST=DIRTY`，删冗余后 CLEAN。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：未在陈旧树上跑完整 perf 三阶段（耗时且需空闲机器），只验证警告触发；`build/wsl-release-native` 仍未重建。

- [x] 阶段 4dg（轮次 762）：`check-missing.sh`（唯一零引用的审计工具）实测与重写。①**交叉验证结论可信**：独立方法（拼接续行 + `nm -g --defined-only` 全定义符号）得 473 声明 / 727 定义 / **0 缺失**，与原脚本一致。②**盲区证实（`w762_wrap.sh`）**：原正则 `grep -oE 'AEAD_API[^(]*...'` 是行导向的，夹具里跨行声明**完全漏掉**；另 `awk '$2=="T"'` 只认代码段符号。③**当前是否触发（`w762_wrapped.py`）**：476 处单行 + 2 处跨行，但两处跨行均在 `aead_common.h:47/55` 且是 `AEAD_API` 宏的条件定义，非函数声明——盲区处于**潜伏**状态。④**重写**：Python 解析（拼接 `\<newline>`）、`nm` 取 `$NF`、加 `RESULT:` 判定行、三种零项守卫（无头文件/无声明/无定义符号）、`mktemp -d` + `trap` 清理（原版固定写 `/tmp/*.txt`，并发不安全）。⑤**变异测试**：M1 单行未定义 → FAIL 2/2；M2 **跨行未定义 → FAIL 2/2（旧版会漏）**；M3 对照（跨行 + 真实符号 `aead_any_stream_aad`）→ PASS 0/1。**自捕**：M3 首版凭印象写 `aead_aes256_gcm_encrypt`，`nm` 核实**不存在**，是编的；改用实测符号后通过。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：重写后仍未接入自动化流程（保持按需工具定位，是否接入留给用户）。

- [x] 阶段 4dh（轮次 763）：审计门禁运行器 `check-doc-gates.sh` 自身的两条声明。①**退出码传播**（`w763_runner_mut.sh`）：完整夹具基线 `PASS rc=0`；把 `check-doc-typedefs.py` 改为无条件 `sys.exit(1)` → `FAIL rc=1`，成立。②**失败隔离**（`w763_seq.sh`）：同时破坏首尾两个门禁 → `banners seen: 20`（20 个全跑）、`mutant banners: 2`（两个变异都执行）、`rc=1`，声明成立。③**附带核对退出码契约**（`w763_exitcodes.py`）：`check-missing.sh` 文档 0/1/2 与实测 `pass rc=0`、`missing lib rc=2` 一致；静态扫描报「未文档化 0」是因为正常路径靠落到文件尾返回 0。**自捕 1**：首版夹具漏 `build/`，`check-doc-commands.py` 与 `check-doc-snippets.sh` 失败导致基线假红，差点读成运行器缺陷——「夹具缺陷伪装成被测缺陷」第四次同型。**自捕 2**：M1 用 `sys.exit(1)` 只能证明「非零码被捕获」，已补说明其与真实失败门禁行为等价（运行器只读退出码）。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN 1047**；anchor **GREEN**。未验证：门禁被信号杀死（rc=139）时的处理未单独测试；负控类 stage 的退出码语义未审计。

- [x] 阶段 4di（轮次 764）：清掉 763 的两项未验证。①**信号致死**（`w764_signal.sh`）：完整夹具基线 `PASS rc=0 banners=20`；用 `os.kill(pid, SIGSEGV)`（rc=139）与 `os._exit(137)` 各破坏一个门禁 → 均为 `FAIL rc=1 banners=20`。信号致死被正确计为失败且不短路其余门禁（`cmd || fail=1` 只看非零）。②**负控 stage 静态审计**（`w764_mutation_audit.sh`）：扫描 `aead-mutation.sh` 全部四类失败消息（`SETUP-FAILED`/`NOT DETECTED`/`STILL RED`/`no mutations ran`），检查其后 8 行内是否有 `fails++` 或 `exit 1` → **0 处缺失**。③**动态验证**：直接跑内嵌 no-op 守卫，无改动编辑 `rc=2`、真实编辑 `rc=0` 且内容改变。④**读完 `mutate()` 后确认其设计质量高于预期**：`out == s → exit 2` 防「变异没改到东西却被当 RED」；编译失败归为「weak detection」不算通过；恢复后必须重跑确认 GREEN；并显式说明某处 `blocks - 1` 属语义等价变异故不做。**本轮无产品代码改动，未发现缺陷**（758 以来首个纯验证轮）。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：未实际运行 `aead-mutation.sh`/`digest-mutation.sh`（需逐条重编译，单次超工具时限），静态+内嵌守卫审计不能替代「整套变异跑一遍」。

- [x] 阶段 4dj（轮次 765）：清掉 764 的唯一未验证项——实际运行两套变异脚本。**前置核查**：两套脚本所需的 3 个测试目标（`aead_backend_parity`/`aead_fragment_consistency`/`modes_modes`）在 `build/wsl-release-native` 与 `build` 中都存在且可执行。**实跑结果**：`aead-mutation.sh` → `PASS (7 mutations red, 7 restores green) rc=0`；`digest-mutation.sh` → `PASS (10 mutations red, 10 restores green) rc=0`，后者每条日志带后端层标注（`[soft]`/`[shani]`/`[avx2]`/`[avx512]`/`[bmi]`）证明「钉住实际内核层」的设计生效。**恢复完整性**：三个被变异编辑的源文件里变异特征串出现 **0** 次、两条锚点各命中 **1** 次，恢复干净。**自捕**：`git status` 显示 44 个 `src/` 改动、其中 `aead_gcm.c` 在列，一度疑为恢复失败；核对 diff 后确认是既有的 256→512 注释与常量修正（`fused_group`），与变异无关——判定回滚必须比对特征串，不能只看文件 dirty。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**；MANIFEST **CLEAN**；anchor **GREEN**。未验证：变异日志来自陈旧的 `build/wsl-release-native`（旧 20 小时），未在最新源码树上重跑；依赖加速后端的变异在纯 soft 树上的行为未单独验证。

- [x] 阶段 4dk（轮次 766）：按用户要求清理本地目录垃圾。①**清理前取证**：总体积 3835 MB（`build/` 2585、`.opencode` 618、`tests` 315、`.git` 222）。②**资产/产物判定**：`tests/vectors` 299 MB 的 63 个文件全被 git 跟踪→资产保留；`build/` 与 `.opencode/tmp` 的 `git ls-files`=0 且被 ignore→产物；`.opencode/node_modules` 是插件依赖→保留；`build-deliver*` 被 `rebuild-known-trees.sh` 引用→保留。③**执行**：顶层 9 个 untracked `.obj`/`.log` 删除；`.opencode/tmp` 3 天前中间档 11613 文件/411 MB 删除（463→38 MB）；8 棵零引用零跟踪废弃构建树（`arm32-rebuild`/`cmake-msvc-asan`/`cmake-msvc-x64`/`sp4-mips64-dbg`/`sp4-s390x-full`/`wsl-release-mips64`/`wsl-release-ppc64le-shipped`/`wsl-release-ppc64le`）删除 357 MB。**共回收约 788 MB，3835→3056 MB**。④**自捕（清理过度）**：按 mtime 清理误删了长期验证器 `sp302/mem_hash_anchor.py` 与其依赖 `sp287/sp287_check.py`，`w699_gates.sh` 报 `can't open file`；从 `backups/*.post-sp320`、`*.post-sp319` 恢复后 sp302 立即 GREEN。教训：保留名单必须由**反向依赖查询**（`grep -rl`）推导，不能按文件名白名单。⑤**自捕 2**：清理后只跑 20 doc gates + ctest 就差点宣布完成，这两项**不读** `.opencode/tmp`，掩盖了损坏；必须补跑 `w699_gates.sh`。**清理后全量**：20 doc gates PASS + skip-recording PASS；audit **39/0**；x86 零警告 + ctest **90/90**；MANIFEST **CLEAN 1059**；anchor **GREEN**。未验证：其余 44 棵构建树只做文本引用匹配，未逐棵验证「删除后仍可重建」。

- [x] 阶段 4dl（轮次 767）：清理收尾判定 + 修复 32 位平台真实编译缺陷。**清理部分**：`w767_exact.sh` 首版用 `grep -F` 前缀匹配，被 `wsl-release-native` 命中 `-clang` 变体致所有树显示 ACTIVE；改边界正则后得真实分布。发现 6 棵树不在 `rebuild-known-trees.sh` 注册表（198 MB），但**全被其他脚本引用**（`check-sp4-isa-mnemonics.sh` 等），非垃圾。`.opencode/backups` 1063 文件 sha256 全不同、无重复可回收。**结论：剩余空间无安全可删项**（资产 299 MB 全跟踪、活产物 45 棵树、插件依赖、备份均不可动）。**缺陷部分**：重建 27 棵树得 24 PASS / 3 FAIL；`arm32-check` 与 `i686-check` 暴露 4 个真实 32 位编译错误（`test_aead_any.c` 的 `0x100000000ull` 转 `size_t` 溢出 ×2；`test_aead_ccp.c` / `test_aead_gcm.c` 的 `aead_*_stream s;` 声明在 `#if SIZE_MAX` 守卫外致 unused ×2）。修复：超范围断言用 `#if SIZE_MAX > 0xFFFFFFFFu` 包裹、两处变量声明移入守卫内。**变异测试**：基线 rc=0/0 错误 → M1 拆守卫得 2 错误、M2 移声明得 1 错误 → 恢复 rc=0/0。复验 `arm32-check` PASS、`i686-check` PASS；`riscv64-check` 仍 FAIL 但为工具链缺 `zbc`/`zkne`/`zknd` 扩展（环境限制）。全量：x86 零警告 + ctest **90/90**；20 doc gates PASS；audit **39/0**。未验证：`riscv64-check` 的扩展缺失是否应加 CMake 探测自动关闭；其余 24 棵树未逐棵跑 ctest（设计上 `rebuild-known-trees.sh` 不跑 ctest）。

- [x] 阶段 4dm（轮次 768-769）：清掉 `check-tree-coverage` 全部 10 个 GAP，并修复由此暴露的真实缺陷。①**GAP 性质判定**：`w769_nature.sh` 证明 10 棵树里 9 棵从无脚本跑 ctest（只做 objdump 审计或配置产物），1 棵仅新鲜度问题。②**4 棵 aarch64 树**（`build-deliver-aarch64`/`w534-head-aarch64`/`w534-seedonly-aarch64`/`wsl-release-aarch64-clang`）缺同 2 个测试 `arm_sve2_chacha20`/`arm_sve2_chacha20_hidden_gate`——是轮 746 修复后才注册的新测试，这些树的 LastTest.log 早于其注册。跑该 2 测试后全部转 `OK evidence=MERGED`。③**5 棵 sp4-\\* 树**：`add_test` 已带 `qemu-*` 前缀（模拟器均在位），从未跑过。`setsid nohup` 后台跑完整套件，**全部 100% 通过**（71/71/70/71/71），其中 `pq_slhdsa` 实测 1109.67 s Passed（推翻了「qemu 下不可完成」的旧假设，`w545-s390x` 的 CostData 记录 932.98 s 亦为铁证）。④**`riscv64-check` 两处真实缺陷**：(a) 旧 `CMakeCache.txt` 的 `CMAKE_C_FLAGS` 为空（toolchain 后来才加 `CMAKE_C_FLAGS_INIT`，INIT 只在首次生成缓存时生效），导致 `unrecognized opcode 'aes64esm'` 构建失败——`rm -rf` 后重建即修复，`CMAKE_C_FLAGS=-march=rv64imafdc_zkn_zknd` 正确继承；(b) 构建成功后 `soft_core` 测试失败，`test_core_utils.c:994` 期望 `AEAD_ERR_NOT_SUPPORTED`(-6) 实得 `0xfffffff9`(-7 `BACKEND_UNAVAILABLE`)。⑤**真实产品缺陷（最重）**：`src/core/aead_core.c` 的 SP4 case 分支把 5 个架构 id（RISC-V/PPC64LE/S390X/MIPS64/LOONGARCH）列在**同一 case 块**，但一个构建只定义一种 `AEAD_ARCH_*`，其余 4 个 id 是「本构建未编译」。原代码先查 `aead_backend_available()`，对未编译 id 返回 `BACKEND_UNAVAILABLE`，而 `default` 分支（同轮新增）已正确改为先查 `aead_backend_compiled()` 返回 `NOT_SUPPORTED`——两个分支语义不一致。修复：SP4 分支同样先查 `compiled` 再查 `available`。⑥**同型排查（C9）**：`sp4-ppc64le` 同样 `soft_core` 失败（证明缺陷跨 SP4 架构），修复覆盖全部 5 个架构；`x86_selftest.c:210` 先 `has_table` 已正确；`aead_cpu.c:917` 是 force-set 的 `D6: no silent fallback` 约定，非同型；`aead_core.c:425` NEON 分支只列单一 id，无同型。⑦**变异测试**：`Passed → Failed（移除 SP4 的 compiled 检查）→ Passed`，修复为活代码。⑧**门禁变异**：`check-tree-coverage` 对 `w534-seedonly-aarch64` 做 `OK → GAP（同时移除 log 与 CostData 见证）→ OK`；另发现 `M1`（只删 CostData 末行）**仍 OK 是正确行为**（判据为 `log ∪ CostData`，该测试仍在 log 中）。⑨**全量**：27 棵注册树重建 **27 PASS / 0 FAIL**；x86 零警告 + ctest **90/90**；`riscv64-check` 71/71；`sp4-ppc64le` 71/71；`check-tree-coverage` **GAP 10 → 1**（当时 `sp4-s390x` 尚在后台跑；该树随后独立完成 **71/71 rc=0**，最终 **GAP = 0 / `RESULT: PASS -- every configured tree has been executed`**）。未验证：`build-deliver` 等树重建后未逐棵跑完整 ctest（新鲜度 GAP 已清，但「重建后测试仍绿」由后续门禁覆盖）。

### 真硬件复验（唯一未完成项）

- [ ] （用户可选）在真 s390x/riscv64/loongarch64/mips64 硬件上重跑 KAT 与变异，补齐阶段 5 的未验证项。
