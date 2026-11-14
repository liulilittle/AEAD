# memory.md — Reusable engineering memory (cross-project)

> 重建说明：2026-11-11 12:57 `F:\AEAD` 源树被外部清空；13:36 起本目录四文件曾为 88/38/57/40 行骨架；2026-11-11 21:47–22:09 `.opencode\` 又被重置为 opencode 插件 node 项目（package.json 依赖 @opencode-ai/plugin 1.19.5），四记忆文件与 `sp241-recovery\` 一并丢失。本文件为 2026-11-12 第二次重建的骨架，非逐行原文；原 2086 行版本（含大量审计经验）已无本地副本，若用户从 VCS/备份恢复，须以恢复出的全文为准覆盖本文件。
> plan/process/discover.md 的原始版本（memory.md 原 2086 行、process.md 原 3318 行等）
> 在 12:57 的外部事件中被删除；本版由当前会话上下文重建，**非逐行原文**，仅作恢复起点。
- 绿 KAT 不等于 ISA 路径编进了二进制：必须用 `objdump -d` 数出目标 ISA 助记符（如 SVE 的 svxar/svld1/svst1），否则 KAT 可能全跑在 soft 回退上而假绿。
- `aead_ranges_overlap`（`src/core/aead_core.c`）语义为**严格物理重叠**：`a==b` 返回 1（exact equality 也算重叠）；公开头 `include/aead/aead_common.h` 文档写明 `"1 for exact equality too"`，54 处活调用（`aead_hchacha20` 的 subkey/key、`aegis`/`ascon`/`siv`/`common` 的 tag/aad 检查）依赖此严格语义。`aead_partial_overlap` 才是 in-place 例外（相等返回 0）。SP449(b) 曾误改前者为 in-place，SP240 已修回。
- 统一行为前必须全库枚举调用点并核对文档契约，不能只凭「统一/一致性」动机改语义（SP240 教训）。
- `QEMU_CPU=max` 入口的 SVE 测试必须配 `AEAD_SVE2_TEST_REQUIRE=1` + `require_or_fail()`，否则无 SVE2 的 qemu 会因 skip 而假绿。
  randomized inputs incl. edge lengths (0,1,15,16,17,63,64,65,127,128,129,1000,4096) and by
- 9p（/mnt/f on WSL）在 Windows 侧改动后会出现 stale dentry：`ls` 可见但 `stat` 报 `No such file or directory`、`ls -la` 显示 `-?????????`；此类「存在」不可信，须 Windows 原生视图交叉复核。
- Never trust a single backend: every accelerated path must be compared against portable path
  on same machine, and both against OpenSSL.
- `F:\AEAD`：纯 C99、零依赖加密库（R1）；C++ header-only RAII（R2）；AES/SM4/ChaCha20/Poly1305/XChaCha20 及 AEAD（R3–R6）；全 CPU 指令集加速按实测工具链能力驱动（R7/R7b）；OpenSSL 差分/KAT（R8）；qemu 门控（R9）；英文代码注释+双语文档（R10）；可复现基准（R11）；同机性能明显超过 OpenSSL（R12）。
- P0–P10 在事故前均 `[x]`（SP238 收口 P9）。gap #34（RISC-V/LoongArch GHASH 归属）由 D-142 闭环；#35（RISC-V 无性能数字）因无真机、qemu-user 不建模流水线，留 `build/RISCV-KERNEL-PERF.md` 指令数证据 2.04x 作诚实处置。
  `[BASH:]`/`[READ:]`); unproven defects must not be reported. Four-step form: (1) find problem
  (read tool/probe before conclusion), (2) root cause (`根因:`/`ROOTCAUSE`), (3) plan
- Never trust a single backend: every accelerated path must be compared against portable path
- WSL：`wsl -e bash --login -c "cd /mnt/f/AEAD && <cmd>"`；PowerShell 会拆散 `|(){}` 与复杂引号，长命令写入 `.opencode/tmp/*.sh` 后用 `bash` 执行；多行 for 循环在 `-c` 内会被截断，必须落脚本。
- 交叉工具链：`aarch64-linux-gnu-gcc`、`qemu-aarch64 -L /usr/aarch64-linux-gnu` 可用。SVE2 可达性：`-cpu max|cortex-a710` → HWCAP_SVE=1 HWCAP2_SVE2=1；`cortex-a53|neoverse-n1` → 0。
- CPU feature gating must be testable under qemu (`-cpu qemu64` no AES-NI, `-cpu max` all).
- AVX-512/VAES code must not be entered unless OSXSAVE + XCR0(opmask/ZMM) confirms OS support.
- Constant-time discipline: table lookups indexed by secret data only in documented soft/reference
- `F:\$RECYCLE.BIN` 0 个 `.chk`；F: 无 VSS 快照（vssadmin 仅列 C: 2026/11/8 快照）；无 AEAD `.git`/`*.bundle`/归档；`AEAD-wt`、`main-backup-1793093200`、`AEAD.bak`、`AEAD.git` 均不存在。
- `/home/jay` 下 `aead-verify`(5992 文件)、`aead-final`(5879)、`native-ctrl`(5871)、`sp6b`(866) 均为 **10-21 前、pre-SVE2** 快照，`sve2=no`、`aead_arm_sve2_sha256_blocks` 全盘 grep 为空；其 `.opencode/memory.md` 仅 58 行，非 2086 行原文。
- AVX-512/VAES code must not be entered unless OSXSAVE + XCR0(opmask/ZMM) confirms OS support.
- Constant-time discipline: table lookups indexed by secret data only in documented soft/ref backend.
- Endianness: all AEAD bit orders defined by specs; never rely on host endianness for GHASH/Poly1305/counter.
- Overlap (in-place) must be handled: all one-shot APIs must accept in == out. Test explicitly.
- Benchmark methodology: cycles/byte at >= 4 KiB; report 64B/256B/1KiB/8KiB/64KiB; never a single number.
- `.opencode/`：四记忆文件（2026-11-12 二次重建骨架）+ `sp241-recovery/`（二次重建，4 件：run_sp241_checks.sh 86L/4840B verbatim、apply_sp241.py 133L/4558B、test_arm_sve2_sha256.c 296L/9596B、README.md 98L/6407B；均经主代理独立验证：py_compile/bash -n OK、桩树幂等 byte-identical、正确变异红→绿）。`run_sp241_checks.sh` sha256=`bfdb2b073086217f7e24df8e50783989eff739355331b5ee49359ab11051579f`。
- 三件重建资产**非逐字原文**：函数签名/harness 名/aead_add_test 宏参数须按恢复后真实头文件核对，已在各文件头与 README 双重声明；源树恢复前 SP241 全部运行期验证=未验证。
- OpenSSL 3.0.13 `libcrypto.so.3` DOES contain VAES-512 + VPCLMUL-512 GCM path. Earlier "0 vpclmulqdq"
  was false negative from AT&T spelling (`vpclmullqlqdq`). GFNI count = 0 (GFNI SM4 can win).
- GHASH bit order BITREV8 x2 + mod f; reduction constant 0x87 (fold), not 0xc2.
- 变异测试探针必须与被测真实运行上下文同构（如脚本的 `HERE=dirname(__file__)` 与同目录资源）；`rc≠0`/ABORT 属探针失败而非「红」，不得据此宣称红→绿；偏差未纠正前禁止采信（见 discover.md D-mutation-probe-flawed）。
- `.opencode/` 可能被 opencode 插件自身重置为 node 项目（package.json/node_modules），关键资产不可只存单一目录；必要时须跨位置留副本（本会话已有教训，待用户恢复后落实）。
## Rejected anti-patterns
- Hand-rolled bignum/GF arithmetic without test vectors.
- Hand-rolled bignum/GF arithmetic without test vectors.
- Reusing one context struct for encrypt and decrypt schedules without explicit flag.
- Reusing one context struct for encrypt and decrypt schedules without an explicit flag.
- Writing specification constants into task brief from memory. Cite RFC section or fetch source.
- Treating a test as source of truth when it disagrees with RFC. Probe library, compare second implementation.
- Treating a test as source of truth when it disagrees with RFC. Probe the library, compare a second implementation.
- Reading only ciphertext-match/mismatch bit. In AEAD, ciphertext match + tag mismatch means AAD/nonce wrong.
- Assuming a name shape encodes a protocol version. IANA TLS 1.3 suites lack `_WITH_`, but so do RFC 9150 suites.
- Assuming a name shape encodes a protocol version.
- **"No callers" is a grep claim, not a file-scope claim** (SP240/D-503): before declaring a
  helper dead or unifying two similar helpers, count every caller repo-wide and read the public
  header contract; deliberately different helpers (partial vs ranges overlap) must stay different.
- TLS 1.3 `legacy_record_version` is 0x0303 for every record except initial ClientHello (RFC 9846 s.5.1).
- TLS 1.3 outer record type always application_data (23); real content type in inner plaintext.
- TLS 1.2 AEAD AAD = seq || type || version || length (plaintext fragment length).
- TLS 1.2 ChaCha20-Poly1305 uses 4-byte salt + 8-byte explicit nonce.
- SSL 3.0 has no explicit per-record IV; padding defines only last byte (POODLE). TLS 1.0 no explicit IV; 1.1+ yes.
- TLS 1.3 Early Secret = HKDF-Extract(0, PSK) with BOTH salt and (absent PSK) IKM = HashLen zero bytes.
- RFC 10015 (2026-07) deprecates TLS 1.2 static RSA kex and non-ephemeral FFDH (MUST NOT offer).
- TLS 1.3 `legacy_record_version` is 0x0303 for every record except initial ClientHello (s.5.1).
- TLS 1.3 outer record type always application_data (23); real content type in inner plaintext.
  5082aa2b`; GB/T 32905 publishes only "abc" and "abcd"x16.
- Ascon-Hash256 (SP 800-232): rate 64 bit (8 bytes), capacity 256, a=b=12, p[12] everywhere, IV `0x0000080100cc0002`.
- RC2 (RFC 2268): `key_len` and `effective_bits` independent; `T1 = ceil(bits/8)`, `T8 = 8*T1 - bits`.
- OpenSSL RC2 is NOT conformant below 128 effective bits; use RFC KAT as oracle for RC2.
- OpenSSL 3.0.13 has no IDEA; verify against published vectors.
- IDEA (RFC 3058) key schedule: cut 128-bit key into eight 16-bit words; rotate WHOLE key left 25 bits; repeat.

## Benchmark discipline (learned the hard way)
- A benchmark's four classic omissions: dead context, key schedule inside the timer (AES-CTR 0.15 -> 0.50 cpb), timing after `aead_key_clear` (returns an error ~60 cycles), and an invariant volatile sink the compiler can remove. 0 cpb means integer truncation; one 64 KiB pass is too short, repeat 8-16x per round.
- Never compare two backends one run each: interleave in one process, >= 5-6 rounds, quote the minimum and its spread. Current ratios live in `plan.md` only -- a copy here goes stale and hides real defects.
- A benchmark must prove both sides did same work: distinct input/output buffers, matching denominator, memcmp outputs.
- A dispatch gate excluding a fast path is worth re-deriving; bulk CBC gate cost 30x on common call shape.
- Verify revert actually reverted; glob `cp` can restore backup of file just edited.
- Before applying textbook serial-chain fix, decide latency vs throughput bound. SHA-512 2-stream interleave 1.00-1.03x.
- `grep -c <mnemonic>` over AT&T disassembly is false-negative trap; count shared substrings or use `objdump -M intel`.
- For drifting host, use per-sample paired ratio (median of adjacent ratios), not ratio of medians.
- GCM naming `prev[8]` beats unrolling: pointer parameter forces reloads; named registers + constant indices improved 1.43x -> 1.37-1.39x.
- GHASH aggregate more blocks per reduction: 8 -> 16 blocks per iteration took GHASH 0.239 -> 0.145 cpb, GCM 2.16x -> 1.77x.
- `aead_test_key_set()` pins the key to the soft backend; use `aead_key_init()` to exercise the accelerated path at the mode layer (`tests/aead/test_aead_backend_parity.c` is the only test that gets there).
- A new test must be mutation-tested; `scripts/aead-mutation.sh` is permanent AEAD/mode mutation gate (5 mutations RED then GREEN).
- A mutation that does NOT fire is a finding and often means the wrong test target (check which test references the function). `hold` is a second output cursor in block-mode decrypt: the bulk CBC gate must flush it before writing.
- Bulk-bypass audit checklist: (1) what withheld state affects output position? (2) does gate check all? (3) if only alignment, does something else drain rest first?
- `aead_any_stream_init` supports only GCM/CCM/EAX/OCB; SIV/GCM-SIV no streaming; ChaCha20-Poly1305 uses raw key context.
- Fragmentation consistency separate from KAT; `test_aead_fragment_consistency` compares fragmented vs one-shot including tag.
- Diff disassembly before benchmarking codegen change; byte-identical object means hypothesis wrong.
- Docs numeric sweeps: classify CURRENT CLAIM vs HISTORICAL RECORD.
- A test with OOB read can pass on x86 and fail on aarch64; suspect test indexing first.
- clang 18.1.3 miscompiles wide VPCLMUL fold when inlined; fixed by `-fno-inline-functions` on AVX-512/VPCLMUL files under Clang.
- ARM crypto intrinsic mappings: `vsha512su0q_u64(a,b)` asymmetric; `vsha512su1q_u64(a,b,c)` = a + c + s1(b); `vsha1h_u32(x)` = rol(x,30); SHA512H2 S0 reads `y.lo`.
- `-march=armv8.2-a+sha3` does not define `__ARM_FEATURE_CRYPTO`; check object size when kernel seems not to run.
- AEAD kernel rule: GHASH folds CIPHERTEXT (encrypt: output; decrypt: input); capture before store when `in == out`.
- Poly1305 NEON groups the 5x5 convolution by h index (not output index); sweep lengths 0..256.
- "Vectorised" != "faster": count multiply instructions; hoist loop-invariant operand.
- Architecture identity does not cover compiler identity; `scripts/cross-arch-identity.sh` compares five configs including MSVC.
- cl.exe writes CRLF: strip CR before matching.
- `__attribute__((aligned(n)))` and `__declspec(align(n))` disagree on `sizeof`; declare tail padding explicitly.
- `AEAD_ALWAYS_INLINE` in `aead_common.h`; never spell `__attribute__((always_inline))` directly.
- `src/core/aead_atomic.h` owns load-acquire/store-release/CAS.
- gcc warnings not superset of MSVC; MSVC C4701 found uninitialised return gcc missed.
- Distinguish "compiler is right" from "compiler cannot prove it".
- MD5 0.83x is shape-confirmed dead end.
- When two implementations of same family sit side by side and one is slower, diff their SHAPE first; BLAKE2s rewritten into BLAKE2b shape: 0.63x -> 0.83-0.91x.
- A test whose oracle is the code under test cannot fail; `test_backend_reachability` re-derives ARM feature bits from `getauxval`.
- Hand-written modular reduction needs exhaustive validation and bit-width check; `mu` must be floor(2^k/q) exactly.
- A capability query must be compiled under same macro conditions as kernels it authorises; ARM32 digest CE dead code fixed.
- A backend compiled but never selected cannot be caught by tests; compare executed work for same binary on two CPUs.
- Executed-TB count (`qemu -d exec`) is blind inside loops; use for whole-program path comparison, not per-block loop kernel.
- Fewer register spills is not the goal; 4-block rolling fold cut spills but raised executed TBs; reverted.
- Under qemu, wall-clock cannot compare two code paths; use executed TB count or static instruction count.
- A negative control is worthless until hazardous instruction is in binary; check with objdump.
- 16 vs 32 NEON registers changes kernel viability; fused GCM needs ~27 live vectors.
- ARM32 support exists; AArch32 splits crypto features across two auxv words: NEON in `AT_HWCAP` bit 12; AES/PMULL/SHA1/SHA2 in `AT_HWCAP2` bits 0-3.
- `AEAD_LEN_EXCEEDS(len, limit)` handles 32-bit limits; use it for length-limit checks.
- `aead.hpp` uses `template <typename T> T *as()` to avoid 32-bit cast alignment warning.
- **A mutation script that snapshots "the file as it is the first time I run it" silently reverts every fix made afterwards.** SP203's harness saved a backup on its first invocation, which still held the buggy guard; a later `restore` wrote that guard back, and a whole verification chain (C0, ctest, mutation, A/B) then ran on reverted code -- KATs green, ASan red, which is what finally exposed it. Re-take the snapshot on every apply, and end every mutation loop by checking `sha256sum` against a baseline generated AFTER the last fix, never by "restoring some old file" (D-445).
- **PQC Keccak is NOT at its floor.** The earlier "1.00x, gcc already unrolls" note was falsified by SP201: the sponge absorbed and squeezed one byte at a time, and 8-byte lanes cut x4 squeeze 1917 -> 1165 cycles (-39%). Check the byte-level loops around a permutation before declaring the permutation itself optimal.
- Mechanical rewrite must be verified by diffing each changed line; regex broke cumulative length checks.
- Building for 32-bit is a cheap correctness audit.
- `cmake --build` exit 0 / "no work to do" is NOT evidence the edit compiled; verify the object timestamp or symbol size. Same family: a `#if`-guarded skip branch that was never compiled is dead code -- toggle the macro and build it once (SP160).
- **A "second implementation" must own its own teardown.** The whole-call OpenSSL variant finalised inside the timer and the harness then ran the ordinary teardown, finalising twice. AES-GCM/CCM cached their tag so nothing showed; ChaCha20-Poly1305 returned the empty-message tag and every row printed UNVERIFIED while our bytes were correct. Corollary: when the soft column sits within 10% of the accelerated column on a mode whose portable path is 7x slower, the legs are running the same code -- suspect the pin (SP160, D-400).
- **A serial mode's cpb is meaningless without a same-shaped reference.** SM4-CCM's 20.6 cpb looked like a 25x defect next to AES-CCM's 1.78 until the same serial shape was priced with OpenSSL AES-CBC: 22.3 cyc/block for AES vs 307.1 for SM4. The 13.8x is the cipher (32 rounds of GFNI S-box plus L() vs 10 aesenc), not the mode. Measure the round-dependency floor first (SM4: 11.57 cyc/round x 32 = 23.14 cpb, which the existing 8-lane kernel already beats at 17.2 because independent blocks overlap); then a serial MAC landing between the two is finished. Corollary: a high `ratio_soft` often means both legs hit the same serial wall, so the ratio shrinks -- not that acceleration is weak (SP162, D-402).
- **An artefact that records only WHEN it was made cannot say WHICH code it describes; without an input fingerprint, stale data is indistinguishable from fresh.** `perf_floor_headroom` reads a benchmark report that carried a wall-clock `generated:` stamp and nothing else. Editing a kernel left the report untouched and the gate still returned PASS, because no link existed between the numbers and the source they came from. Fix it by fingerprinting the inputs on the WRITING side (sorted path+sha256 of `src/**/*.{c,h}`, hashed once more), and RECOMPUTING that fingerprint on the READING side -- the two implementations must be byte-identical, so verify they agree on the same tree. Then treat three cases, not two: no fingerprint -> SKIP (cannot validate, regenerate), mismatch -> FAIL (the report describes code that no longer exists), match -> judge. And when testing such a link, run the real generator at least once: a hand-injected fingerprint only proves the consumer compares strings, not that the producer ever writes one (SP182, D-423).
- **The fingerprint's file set must be complete, and unknown extensions must fail loudly** (`.inc` kernel bodies were missed twice). Use an allowlist plus a documented skip list, and make any extension in neither list a hard error on both sides, so new file types must be classified (D-424).
- **Threshold logic needs its boundaries pinned by fixed inputs, not by whatever the host happens to produce.** The gate's five-way ratio verdict (impossible-fast / PASS / KNOWN-GAP / FAIL-known-gap / FAIL) only ever reached two of its branches on this machine, and the 0.80x and 1.10x boundaries were never exercised; an inverted ratio or an off-by-one threshold would have stayed green. Pin each branch and both sides of each boundary with synthetic inputs driving the real function, assert the exact status string, keep the selftest free of build/bench dependencies so it runs anywhere, and prove it can fail by mutating each decision (SP188, D-429).
- **A selftest whose cases each trip several rules provides zero coverage of any single rule.** Four of five gate rules could be disabled and the 14-case selftest stayed 14/14: the acceptance question is "which single deleted rule turns THIS case red". Isolate by keeping other rules' inputs healthy, and use EMPTY arrays rather than SKIP rows for "nothing ran" (a skip also trips the skip-waiver). Two traps: bash is dynamically scoped (a harness `local id` is clobbered by the callee's global `id`), and a multi-part selftest's CTest assertion must anchor on the AGGREGATE line because `PASS_REGULAR_EXPRESSION` short-circuits the exit code (SP189, D-430).
- **A feature that is complete but never selected by the default path is not a feature; a floor nothing measures is not a gate.** `sha3-512` had a normalizer alias, a floor (8.2800), a floor source, and a benchmark dispatch, but was absent from the `--primitives all` expansion -- so a default gate run measured seven primitives and the SP174 floor (whose own red proof showed the old 13.90 floor let a 60% regression pass) was never exercised. The root cause is a set constant hand-copied into four places (the `all` expansion, the `--help` table, `normalize_primitive`'s case arms, `floor_for`'s case arms); adding one primitive updated some but not all. Fix the class: one `ALL_PRIMITIVES` array read by every consumer, plus a selftest that pins the invariant -- every canonical name has a non-empty floor and a non-fallback source, `expand all` equals the list in order, every alias maps into it, and every canonical name has an EXPLICIT alias arm. Three traps when mutating this: (a) a mutant that breaks parsing (rc=2) is not a red proof (D-317) -- replace the whole arm so it still parses; (b) a `*)` fallback that echoes unknown strings makes "alias maps back" vacuous for a deleted label, so require the literal label too; (c) an order check that takes its expected value from the same array it mutates is a tautology -- the expected value must come from an independent source (SP190, D-431).
- **A guard that has only ever seen a good input has not been shown to reject a bad one.** The floor-headroom consumer was exercised solely by the one PASS report this host produced, so its single failing branch (an unjustified floor above the measurement) had never executed; an inverted comparison, a widened threshold, or a design-point check that accepts anything would all have stayed green. Fix the class, not the instance: synthesise inputs whose verdict is known by construction, run the real implementation on them, and assert both the exit status and the stated reason -- otherwise "passes for the wrong reason" counts as green. Cover the forward direction too, keep the suite free of external state so it runs on a clean checkout, and prove the selftest itself can fail by breaking each decision in turn (SP187, D-428).
- **A verdict about a load- and uarch-sensitive measurement must carry the conditions it was taken under, and a guard should require them without judging them.** The floor gate produced cpb numbers whose validity depends on host load and whose floors are micro-architecture models, yet recorded neither the load nor the CPU model -- its own report later had to admit "the gate does not record load". Record the conditions (CPU model, load immediately before and after, nproc) and have the consumer require them (absent -> SKIP), but do not fail on the values: a busy host is not an invalid measurement, and refusing on load would make the gate unusable. State the residual scope honestly -- this guarantees the conditions are DECLARED, not that they are CHECKED (SP186, D-427).
- **A validator that infers "the project root" from its own location makes the verdict depend on the caller's directory.** The floor gate's consumer guessed `dirname(dirname(report))` and fell back to `os.getcwd()`; it happened to be right only because the CTest entry sets `WORKING_DIRECTORY` to the source tree. Run the same report from the build directory and it printed "the kernels changed" -- a confident, false accusation caused only by cwd. Fix: the artefact must record the root its paths are relative to (`- source root:`), all paths in it must be relative to that root, and the consumer must prefer the recorded value, falling back only when it is missing, with the fallback's old (cwd-dependent) behaviour preserved rather than silently "fixed" (SP185, D-426).
- **Proving WHICH SOURCE was measured is not the same as proving WHICH BINARY measured it.** A source fingerprint leaves out the compiler, the optimization flags, and the benchmark harness itself if it lives outside the fingerprint scope. Record and re-check the SHA-256 of each executable that produced the numbers; when the library is linked statically that single hash covers source + flags + compiler + linker. Two preconditions must be measured, not assumed: rebuilds must be byte-reproducible (otherwise the check is pure noise), and the honest failure direction is a conservative false alarm -- a report cannot tell an edited label from an edited measurement loop, so "regenerate" is the only safe answer (SP184, D-425).
- **A gate that consumes an artefact produced by another gate must distinguish "missing" from "unreadable", or every clean checkout is red.** `perf_floor_headroom` read the benchmark report and its CMake comment promised to SKIP when the report was absent; in fact the script exited 2 and CTest reported Failed. The report is generated by a manual, load-sensitive gate that is deliberately excluded from the default test run, so a fresh clone could never get a green suite without running benchmarks -- which breaks the "all ctest green" acceptance rule in exactly the environment where it matters most. The fix is three-way: missing -> SKIP (exit 77 plus CTest's SKIP_RETURN_CODE/SKIP_REGULAR_EXPRESSION), present-but-unreadable -> still FAIL, readable -> judge. Keep the failure branch: making every "cannot read" a skip would let a real defect through silently, which is why the mutation that passes a directory as the report must still exit 2 (SP181, D-422).
- **Compute the ABSOLUTE best case before writing any code: `current x (1 - removable fraction)`, and compare it with the target.** Three rounds were spent on AES-GCM (overlap, CLMUL throughput, reduction cost) because each looked at one component's share. The number that should have ended it in round one: even if the GHASH reduction cost NOTHING -- impossible, it is the definition of GHASH -- the fused kernel would go from 0.1911 to 0.1544 cpb against OpenSSL's 0.1522, i.e. 1.015x, a tie. When the ideal outcome still misses the target, the whole direction must be closed before it is started. Pair it with an instruction floor from the other side: GHASH needs 32 blocks x 4 CLMUL / 4 lanes = 32 VPCLMULQDQ per 512 bytes, and the kernel has 34, so both the ceiling and the floor say there is nothing there (SP180, D-421).
- **"This component is N% of the runtime" and "making it cheaper would recover M%" are different measurements, and only the second one justifies work.** Removing the GHASH reduction from the fused AES-GCM kernel entirely took it from 0.2044 to 0.1652 cpb (19.2% of the kernel), which looks like an obvious 19% opportunity. Halving its frequency recovered 2.3-3.0%. Two reasons, both fatal: the reduction's ALU cost is already optimal (three equivalent implementations: 7.69, 7.58, 12.85 cycles per call), and 2.6x of its real cost is a cross-group serial dependency (20.1 cycles in situ versus 7.7 standalone) that cannot be removed by running it less often -- fewer reductions need `H^(32d)` rescaling, which adds work. Measure the removable amount, not the share, before designing anything (SP179, D-420).
- **Before claiming "there is still N% left to optimise", measure the instruction's saturated THROUGHPUT, not its latency, and compare the gap against `count x throughput` -- not against the cost of some other kernel.** The fused AES-GCM kernel was believed to have 77% of its GHASH cost left to recover, because "overlap achieved = 1 - (fused - ctr)/standalone_ghash" treated GHASH cost as reducible to zero. A chain-saturation probe showed VPCLMULQDQ throughput is 1.042 cycles/op on zmm (one chain = 2.075 = latency; two chains already saturate; 4/8/16 flat), and 32 CLMULs per 512 bytes is 0.0651 cpb against 0.0671 measured -- 97% of the "overhead" is raw execution-unit occupancy, which no scheduling change can remove. Five attempts to restructure the loop (fewer spills, different dependency graph, 16-block groups, rotating accumulators, Karatsuba) each moved it by less than 2% or made it worse, because a saturating throughput floor is not a scheduling defect. Reducing the CLMUL count is not enough on its own: Karatsuba (4 -> 3 CLMULs) added four xor/shuffle instructions and won only 1.1%, which shows the saturated resource is the whole vector port, not the CLMUL unit alone. The model that fits both measurements is `overhead ~= (clmul_count x 1.042 + other_vector_ops x their_own_throughputs)`, and any rewrite that trades CLMULs for other vector ops will cancel out (SP178, D-419).
- **"Both units are independent" and "the fused kernel overlaps them" are different claims; measure the second by ablation, not by microbenchmark.** A port probe showed 8 VAESENC + 8 VPCLMULQDQ interleaved cost exactly the AES-only time (0.543 vs 0.538 cycles/op), so the hardware can overlap perfectly. But the shipped fused kernel still pays the FULL GHASH price: four kernels differing in one thing each gave CTR 0.1423, +powers-table 0.1457, +1 CLMUL/round 0.1469, +4 CLMUL/round 0.2167 against a standalone GHASH of 0.0969 -- 23% overlap achieved. One CLMUL per round is free; four plus an accumulator is not. Paper capability is not measured behaviour, and the ablation ladder is how you tell: add one component at a time and watch where the cost jumps (SP177).
- **A test that recompiles the source must be given the build's flags, never strings it writes itself.** `test_gcm_fused_spills` compiled with `-O2 -mavx512dq`; the library builds that file with `-O3` and WITHOUT `-mavx512dq`, because `gcm_vaes512.c` matches the `_vaes512\.c$` branch. So it asserted on a translation unit nobody ships -- an `-O0` mutant pushes spills from 63 to 912 and the old test would never see it. Derive the flags from `CMAKE_C_FLAGS_<CONFIG>` plus the same ISA list the library target uses, and add a sanity assertion on the instruction count, because `-O2` and `-O3` can produce identical counts and the count alone cannot tell you which level ran (SP177, D-418).
- **Two different implementations measuring the exact same number is an instrument failure, not a finding.** Three A/B runs of an interleaved vs a plain AES-GCM kernel all returned 0.218964. The benchmark statically links libaead.a and `cmake --build --target aead` does not relink it, so the bench binary was 1h11m older than the archive and every "variant" was the same old code. Rebuilding the BENCH target explicitly (and asserting the binary is newer than the archive) produced 0.2163 vs 0.1751 -- a 23.5% difference that did not exist before. Check timestamps whenever a benchmark is statically linked.
- **`always_inline` is not a semantically neutral annotation, and a large speedup measured without a correctness run is worthless.** The 23.5% "win" above was real as a number and wrong as a result: the same change made aead_gcm fail 31 checks and backend parity fail 25 (AES-GCM from n=4096 up), because inlining changed the lifetime analysis of a `__m512i v[8]` array parameter and exposed undefined behaviour. Without the inlining the change was CORRECT but 23% SLOWER than the original. Order of acceptance is correctness first, performance second, always; and rolling back is a legitimate conclusion -- the round produced no speedup, and saying so is the finding (SP176, D-416).
- **When one algorithm is N-times slower in one mode than another, ask about the DATA DEPENDENCE SHAPE before suspecting the implementation.** SM4-GCM measured 0.91 cpb and SM4-CCM 21.40 on the same cipher -- 23.5x. The code did look like the cause: aead_ccm.c:441 sets `have_cbc = (ref.cipher != AEAD_CIPHER_SM4 && ...)`, excluding SM4 from the batched CBC slot. But CCM's MAC is `C_i = E(C_{i-1} xor P_i)`, a strict recurrence: block i cannot start before i-1 finishes, so GCM's 48-block interleaved kernel cannot be used at all. Measured: the CBC chain is 18.95 cpb, 88.5% of the whole CCM cost; two INDEPENDENT chains reach 14.16 (showing what parallelism would buy, and that it is unavailable); OpenSSL's SM4-CBC is 16.50, so the implementation is only 14.8% behind, not 24x. Comparing against OpenSSL is the fastest way to separate "implementation problem" from "algorithm shape" (SP175, D-415).
- **A dependency-chain probe needs an observable self-check, or you cannot tell "fast" from "never ran".** Three attempts at the SM4 round-latency probe: v1 printed 0.00 cpb because the loop was folded away (the state escaped once); v2 printed 22.85 but its sanity value equalled the initial state, proving nothing ran; v3 wrote the state to a volatile sink every iteration and printed it (`sink=0xfadcbe90`). Neither of the first two numbers was used for any conclusion -- the finding came from a real CBC chain plus an OpenSSL cross-check instead. Any probe whose loop body could be optimised away must print a value that provably depends on every iteration.
- **Two floors for two primitives can be cross-checked against each other.** sha3-256's floor of 4.4000 (rate 136 B) implies 598 TSC ticks per Keccak permutation; sha3-512's floor of 13.9000 (rate 72 B) implies 1001. Same function, 67% apart, so at most one could be right. End-to-end medians resolved it: 614 and 596 ticks, agreeing within 3.1% and sitting ~9% below the isolated probe because the probe is a pure latency chain while a real sponge absorbs a block between permutations and breaks the dependency. Both floors were rewritten from one shared design point (595.8 ticks): 4.3800 and 8.2800. The red proof is what made it urgent -- under the old 13.90 floor a 60% regression still PASSED, so that primitive had never had any detection range at all (SP174, D-414).
- **A normalization reference constant is a measurement, not a configuration value.** digest_ref_ossl() had SHA3-512 = 11.5000 while OpenSSL 3.0.13 measured 7.27/9.12/7.64/7.82/13.80 on this host -- the constant sat above the fourth-slowest run and near the single worst, i.e. it had been copied from a disturbed one. Since normalization is ours*ref/measured_ossl, that inflation reported 8.60 as 12.23 and every sha3-512 figure in two earlier rounds inherited it. Re-measure such constants over several runs, take the median, and write down the sample; a single-run constant poisons everything downstream.
- **Mix best-of-N with best-of-N, or median with median -- never one of each.** The digest path took the smallest raw `ours` and scaled it by a cross-run MEDIAN reference divided by that one run's OpenSSL, so when the fastest own-run happened to coincide with an unusually fast OpenSSL the ratio inflated the result (BLAKE2b raw 1.8986 with OpenSSL 2.0798 gave ref/ossl = 1.052, lifting a 1.90 kernel over its 1.85 floor). This is the identical estimator defect SP170 fixed for the x86 path; the digest path had kept the old form. Normalize each run first, then take the median of the normalized values.
- **A gate's worth is the size of regression it can still catch, not whether its threshold looks reasonable.** Three floors in perf-floor-gate.sh sat ABOVE the low-load measurement (ghash 0.1048 vs 0.0989, poly1305 0.1400 vs 0.1320, sha-512 2.5000 vs 2.4827), so 5-6% regressions were reported as PASS. The fix is NOT to lower the floor to the measurement (that is a tautology, D-411) but to CLASSIFY: observed (floor <= measured, full range) / design (floor above, but the source text says DESIGN-POINT -- legal, yet the lost detection range must be printed) / UNSOURCED (floor above with no justification = defect). scripts/assert-floor-headroom.py, registered as CTest perf_floor_headroom, exits 2 on an unparseable report so it can never pass by accident. And before writing "the file this cites is gone", ls it: the aes-128-ctr prose claimed scripts/floor-model/x86_gcm_model_output.txt had been deleted; it was there all along (SP173, D-413).
- **A mutation that does not apply is not a mutation.** Two failed attempts at the same test: the first mutated ghash, whose floor was already declared DESIGN-POINT, so raising it stayed legal and the assertion was right to pass -- the mutant was wrong, not the test. The second pinned the benchmark backend name as avx512(norm) when the run had picked gfni(norm); the substitution silently did nothing and the "still green" result came from an unmutated report. Mutation scripts must assert the edit happened and must pick a mutant that actually crosses the rule's boundary.
- **Measure the "obvious" scalar loop before rewriting it.** SM4-CTR XORs 768 bytes byte-by-byte while AES-CTR uses `_mm512_xor_si512`, which looks like a free win; isolated measurement gave 0.0504 cpb scalar vs 0.0519 cpb vector -- GCC already vectorized it. Then convert the end-to-end gap into CYCLES before deciding: (11.45-10.63) x 48 = 39.3 cycles per batch, while the wrapper's own work (96 scalar stores + 96 volatile stores) measures 4.26 cyc/block in isolation -- far MORE than the 0.82 gap, so 81% of it already overlaps with the cipher. Calling the block kernel directly (scripts/probes/sm4-ctr-floor-probe.c) gave 10.11-11.63 cyc/block against a 10.63 model, confirming the floor. The remaining headroom is 7.1% end-to-end against 16.9% run-to-run noise: when the prize is smaller than the measurement spread, a change cannot be validated, so it belongs in "quantified and closed", not in "todo" (SP172, D-412).
- **A performance floor is a MODEL of the kernel's shape, not a number.** The SM4-CTR floor read `32 rounds x 13.8 cyc / 128 B = 3.45`, which assumes one block per round; the kernel is 16-lane zmm x 3 interleaved chains = 48 blocks per batch (`src/x86/sm4_gfni512.c:35,224`), and that same file documents 1 chain 22.29 / 2 chains 13.96 / 3 chains 10.63 cyc per block. So the floor should be `10.63/16 = 0.6644`, and 13.8 was an unlabelled middle that matched no configuration. When a measurement reports `impossible-fast`, check the measurement first (here it was real: gfni beat soft 30x), then ask which vector width and how many chains the floor assumed. Never set a floor to today's observation (the gate becomes tautological) nor to single-chain latency (it describes a kernel that does not exist and hides a 2x regression); use the source's stated design point and register the end-to-end gap (gather/scatter, framing) as a known gap (SP171, D-411).
- **Deleting build output silently disables the gates that read it, and a re-build hides the evidence.** After compressing `build/` from 22 G to 40 M every check still passed -- because that round re-ran `cmake --build` (which restores the cross trees) plus ctest. The next standalone `isa-dead-kernel.py --gate` failed with `STALE WHITELIST ENTRIES: 2`: the two LoongArch symbols are only "observed dead" when `build-deliver-loongarch64/libaead.a` exists, and with the tree gutted the gate printed `skipped (no objects)` for that arch, so the whitelist entries looked obsolete. Nothing in the source had changed. Before deleting any `build*` directory, enumerate which gates read it (`grep -l 'build-deliver-' scripts/*.py scripts/*.sh`), and treat a gate's per-arch skip as a hole rather than a pass (SP170, D-410).
- **Cross-run normalization that takes the MINIMUM selects for the noisiest denominator.** `perf-floor-gate.sh` computed `norm = acc * (min_soft/soft)` per run and kept the smallest. Because the denominator carries its own noise (the soft baseline varied 142.9/170.4/148.1 across three runs of one kernel), the minimum is attained exactly when the baseline came out slow -- the reported figure measures which run was unluckiest, not how fast the kernel is. Three runs of one binary spanned 21.8%, and the gate reported a 25% regression against a floor the kernel was at or below. Fix: absolute minimum across runs for the raw number, MEDIAN of the per-run ratios for the normalized one, and emit the gap between them as a noise diagnostic. Quantified rather than asserted: perturbing one run's baseline by +/-20% moved the old aggregation 32.0% and the new one 5.6%. Note the honest caveat -- on those high-load recordings BOTH formulas failed, so this is not "the new one is more lenient"; re-run quiet to judge. Also: this box runs SQL Server, MySQL, MongoDB, RabbitMQ and Redis permanently, so loadavg swings 2.5-16.4 and any cpb claim must be tagged with it (SP170, D-409).
- **A script that echoes an exit code without accumulating it into its failure counter is worse than no check.** `verify-isa-flags.sh` printed `build rc=1` and then `RESULT: PASS`: the build had genuinely failed (the stripped copy has no `src/*_internal.h`, so `tests/pq/*.c` cannot compile) and the code merely echoed the status. The case's real scope was CONFIGURATION (an empty `src/` must not abort CMake), so the fix was to assert the in-scope fact (placeholder generated) and state the build is out of scope -- not to start failing on an out-of-scope build. Same family as thresholds that cite a file no longer in the tree: `perf-floor-gate.sh` justified its 0.1300 floor with `x86_gcm_model_output.txt`, which is gone; the number must be reproducible from a command or it is folklore. Also: a "below the instruction floor" failure means the MEASUREMENT is suspect (a kernel cannot beat the instructions it must run), so keep the branch but name it so nobody reads it as "too slow" (SP169, D-407/D-408).
- **Deleting a stale tree needs a redundancy PROOF, not a glance at timestamps.** Two independent criteria, both required: (1) every relative path in the worktree exists in the live tree (no unique file), and (2) no worktree file is newer than its live counterpart (nothing unmerged). Applied to 17 worktrees of 7.3 G, exactly one held two unique files -- which is why the glance-based "it's from Oct 27, delete it" would have lost work. When walking filenames, never split on `\n` or `\t`: a single path containing a newline became two phantom "missing files" named `cn_count])` and `s=s.replace(const` (SP167, D-406a).
- **A README that says "this assertion depends on machine speed" is a bug report, not a disclaimer.** `async_timeout` asserted that a 2 MB GCM seal could not finish in 1 ms; measured 0.272 ms on this host, so the test failed on fast hardware and passed on slow hardware. Replace speed assertions with deterministic triggers (`timeout_ms = 0` gives an already-expired deadline), and mutate it: setting `-1` (no deadline) must turn the test red, otherwise the assertion never checked the timeout at all. Also check the build MATRIX, not just the CMakeLists: an option defaulting to OFF with no build path enabling it makes its tests dead -- here `AEAD_BUILD_ASYNC=OFF` in both regular trees while `aead::ssl::easy` requires it (SP168, D-406b/c).
- **A name in a vendor's algorithm list is not a capability; the mapping between the two APIs is not a convention.** Before trusting a differential, `EVP_CIPHER_fetch` each mode (OpenSSL 3.0.13: GCM/CCM/OCB/SIV/XTS/CBC/ARIA-GCM/ChaCha20-Poly1305 succeed; EAX/SM4-GCM/SM4-CCM/CAMELLIA-GCM return `unsupported`), and probe the parameter mapping: AES-SIV has ivlen 0 and takes the nonce as the LAST AD component, AES-OCB needs SET_TAG before key/IV init and refuses a 16-byte IV. Also found by probing: OpenSSL's AES-SIV cannot finish a ZERO-LENGTH message -- `EVP_EncryptFinal_ex` returns 0 with no error queued, while 1 byte succeeds -- so that combination is not comparable and must be excluded with the measurement cited in a comment, never a bare `continue` (SP165, D-405).
- **A file marked "skipped for platform X" has nobody covering it on X, and often nobody anywhere.** `test_aead_diff.c` (the AEAD layer's only OpenSSL byte differential: 3 modes x 1200 random cases) was named in exactly one place -- `scripts/build-s390x-endian.sh`, where it is EXCLUDED because the s390x sysroot has no libcrypto. "Skipped here" was read as "covered elsewhere". Every other layer already had a registered OpenSSL differential (digest, sm3, ed25519, x509), so the core looked covered. A file no build ever compiles also has unknown dependency completeness: it was missing `tests/harness/backend_log.c` (needed by `runner.c`) and that only surfaced when I compiled it by hand. Corollary for mutants: if a mutation "changes something but nothing notices", suspect the mutant before the test -- my first mutant bumped `memcpy` by one byte, which the comparison never reads; flipping a tag bit instead produced 320 failed checks (SP164, D-404).
- **A script that exists, runs, and passes is not a gate until something invokes it.** `check-doc-snippets.sh` compiled all 11 doc snippets correctly for months with no CTest entry and `RUN=0`, so the 9 snippets with a `main()` were never executed -- a guide example that stopped working failed no build. Two traps when you add it: CTest's `PASS_REGULAR_EXPRESSION` SHORT-CIRCUITS the exit code (a single match makes the test pass even when the script returned 1), so express every requirement in ONE anchored pattern (`run=[1-9][0-9]* failed=0`) rather than adding a PASS regex to a FAIL regex. And a mutant that deletes the gate itself cannot be caught -- say so instead of claiming all-red (SP163, D-403).
- **A shared report column that one suite never fills is a claim, not a blank.** The digests harness printed `soft 0.0000 ratio_soft 0.00x` on every row because it never built the portable leg at all, while the header advertised the column. Two rules: "not measured" must print -1, never 0; and a whole-table invariant (`rows_with_soft == rows_total`) catches a column populated for one algorithm only. When a tier is resolved once per process, the second leg needs a child process -- and read ITS accelerated column, since the child has no grandchild to fill its own soft column (SP161, D-401).
- `AEAD_ALIGN(n)` on member raises alignment of struct, not containing struct.
- Montgomery reduction returns `[0, 2q)`, not `[0, q)`; code assuming reduced inputs breaks silently.


## Evidence integrity and performance attribution (T395-T405)
- An oracle must be written from the specification, never re-derived from the implementation; a test that shares the code under test only certifies itself green (TLS1.2 RFC 7905: `test_tls_record.c` and `ref_records.py` carried the same 4/8 iv layout bug).
- A stale bench binary can invert a conclusion: verify the measured binary's timestamp/symbols, not just that `cmake --build` exited 0.  Recurred (SP108): the OCB batch "produced no change" because the harness was two hours older than the rebuilt library.
- "Physical floor reached" must be falsified against a same-hardware reference: OpenSSL hit 2.33 cpb on the same core with the same extensions, so the floor argument died.
- `perf stat -e instructions:u,cycles:u` plus IPC separates "instruction count/shape" from "throughput limit": 3112.6 vs 2410.2 insn/block with near-equal IPC located the SHA-512 gap in instruction selection, not physics.
- Scalarisation is an invisible cost: 44 `vpextrq` + 44 `vmovq` per block pulled 128-bit results back to GPRs; AVX-512VL `vprorq` alone moved 1.267x to 1.160x.
- An availability gate can silently route a KAT through the soft path: a kernel must be called directly in tests, bypassing runtime detection, or the pass proves nothing.
- Changing a shared capacity constant to fit a larger curve can break ABI: measure `sizeof`/offsets first (`SECRET_MAX` 64 to 66 pushed a struct from 832 to 960 and broke 1472>1408).
- Signature randomisation that samples too many bits from a curve order wastes retries: P-521 keygen took 18.7 ms at a 1/128 acceptance rate until the top bits were masked to the order length (3.06 ms).
- Platform feature-macro facts must be measured, not assumed: GCC 13 rejects `-march=armv8.2-a+sm3`, but `+sm4` is what defines `__ARM_FEATURE_SM3`, and `eor3/rax1/xar/bcax` only exist in vector form.
- A per-batch bulk return value must be consumed: a short return left the keystream tail uninitialised (10 of 19 blocks written) while the API reported success.
- A patch must be re-applied to a clean tree and rebuilt; that reapplication proves the patch is self-contained.
- Mutation testing is the cheapest proof that a KAT is not self-certifying: three injections into the ARM SHA3/SM3 kernel each produced failures.
- A test harness can carry the bug the report blames on the kernel: a padding-count error (`(pad+8)/64` omitting `rem`) made SHA-256 look broken at len=3 and 56.
## Cross-architecture integration (T430-T439; worktrees retired, exclusive-file + per-dir builds)

- **A green KAT does not prove the ISA path was compiled in.** `sha3_sm3_ce.c`
  and `sve2_kernels.c` once compiled under `-marrmv8-a+crypto`, so both objects
  contained zero `eor3/xar/bcax` while every KAT passed.  Count instructions in
  the built object.
- **Two independent issues can share one symptom** (a `-Wcast-align` portability bug and a
  `-Wmissing-prototypes` on a new file): fix each at its own cause, do not silence the category.
- **`find -executable` and GNU `objdump` both lie about cross artifacts.** The
  former reported no test binaries that existed; the latter cannot disassemble
  LoongArch and reported "0 LSX instructions" for an object with 20.  Use the
  toolchain's own binutils, and `llvm-objdump` where GNU has no backend.
- **`qemu-<triple>` must match the toolchain's endianness**, and the `-cpu`
  model must have the extension under test (see the delivery principle above).
- **An OpenSSL differential test is a native oracle.** Gate it on
  `NOT CMAKE_CROSSCOMPILING` rather than trying to cross-build it; a
  without-sysroot toolchain silently picks up the host `opensslconf.h`.

## Coverage and refactor hazards (T440-T444; the old gap list is fully closed)

Do not judge "has tests" by listing one directory (check `ctest -N`), nor
"has acceleration" by file names (check `build/delivered-isa-census.txt`).
The only real limitation left is RC4: SIMD covers single-block/keystream, no
bulk entry.

- A test that guards a helper is part of its contract: restoring `tls13_append_u16` while its two bounds tests were dropped left the guard uncovered and the aggregate count looked *better*. Compare the **test-name set**, not the check total. A per-connection cost must be priced in microseconds (adding P-521 to the default key_share added 1496 us of keygen against X25519's 150). And a test-registration table inside `main()` cannot host function definitions -- "next to a similar entry" is not the right scope.
- Making the *shim's* capability cache atomic does not remove the race if the *probe* keeps its own `static int`; publish once, after the result is known. A file that shrinks is not a regression (`sha512_avx2.c` 299 -> 210 lines while gaining speed). And a "before" value in a comment is evidence that can be wrong -- paste the red output from the run that produced it (`src=$?` after `| tee` is the tee's status; only `PIPESTATUS[1]` sees the real one). Cross-arch verification must name the emulator matching the toolchain (`mips64-linux-gnuabi64` is big-endian; GNU objdump shows zero LoongArch LSX where llvm-objdump finds twenty).
## Measurement validity (T451-T453) — the most expensive lesson so far

- **A control column that is not pinned during the timed window silently reports the treatment.**
  `bench_ciphers` released the SOFT binding before the TSC window, so "soft" measured the
  auto-dispatched path and `ratio_soft` was structurally 1.000 -- a **false negative** that
  turned ARIA/SEED/Camellia/DES-EDE3 into "no gain". If a ratio column sits at 1.000 +/- 0.01,
  suspect the control; force the fast path off and confirm the number moves.
- **One timing round is not a measurement.** SHA-384 at 64 KiB read 1.058/1.184/1.063 on one
  build: take >= 6 rounds of the minimum, publish the spread, and quote magnitudes (spread 20-80%).
  Record `loadavg` beside every table (one GCM row read 0.36 cpb isolated vs 0.205-0.211 at
  loadavg 238/32) and re-run instead of explaining the outlier away.
- **An isolated component cost is an upper bound on what you can reclaim.** Measure a
  candidate saving as the end-to-end difference between two adjacent call shapes and skip
  it under a percent (the GHASH 15-power table's whole tail path cost 0.25% at 64 KiB).
- **Both sides of a ratio must cover the same work** (OpenSSL's 1190-cycle per-message cost made a 64-byte "3.25x slower" claim compare 12% of its work with all of ours). List each timed region; add a matched-basis column.
- **A guard that can be satisfied by the bug turns a red proof into a silent skip** (skip on a compile-time capability macro; make `verified == 1` a positive assertion). And "statically present", "gate flips", "executes" are three claims: s390x had 16 CPACF instructions and a working gate but zero executions on the shipped qemu model.
- **Pick the disassembler that actually decodes the mnemonics, and reconcile a
  per-function table with the raw mnemonic histogram.** GNU `objdump` cannot
  disassemble every ISA the project ships, and a hand-written table that is not
  cross-checked against the histogram silently disagrees with the object.
- **"Version tolerance" is not "version negotiation"**: a version number that is
  only allowed through, while the key schedule and Finished stay on the newer
  algorithm, handshakes and then fails at Finished against every real peer. A
  protocol version also lives in four places (ServerHello, every record header,
  the TLS 1.0/1.1 MAC input, the CBC IV rules), and before negotiation the client
  must stamp the *offered* version into the ClientHello record header. Keep two
  fields: `version_` (negotiated) and `wire_version_` (what to write now).
- **CBC IV chaining must be implemented in both directions.** Doing only the send
  side makes two identical implementations disagree with each other
  (`record authentication failed`), which is a *better* signal than the silent
  variant where both sides are wrong in the same way and self-interop passes.
- **A seal→open round-trip cannot detect IV reuse.** Both sides using the same
  static IV round-trip perfectly. Assert *ciphertext diversity across records*
  instead, and force ≥2 records (payload > 16 384) so the chain is exercised.
- **`grep -n 'hdr\[1\] = 0x03u'` is a cheap same-shape audit** for hard-coded
  record versions; it found the one path (`NewSessionTicket` via a free helper)
  that kept failing after everything else was fixed.
- **Legacy ServerKeyExchange has no `signature_algorithms` field** and signs with
  SHA-1 (RFC 2246 §7.4.3). The key type comes from the certificate. Emitting the
  TLS 1.2 form makes a 1.0 peer reject the message.
- **TLS 1.0/1.1 `verify_data` DOES go through the PRF**:
  `PRF(ms, label, MD5(HS)||SHA1(HS))[0..11]`. The 36 bytes are the seed. Do not
  "optimise" this into a raw MD5||SHA1 truncation.

## Orchestration and evidence (2026-10-28)

- A shared request-rate quota (15/min) makes parallel subagents look "dead"
  (several go silent or return `APIError: Invalid request` at once): check the
  platform before blaming the brief, and serialise rather than fan out.
- Verify artefact existence before believing a status report -- three "in
  progress" reports produced zero files. When the executor channel is
  unreliable, doing the risky part yourself is cheaper than re-briefing.

## 证据与测试设计（2026-10-28，SVE2 + TLS1.0/1.1 RSA 两轮实战提炼）

1. **自洽不是正确。** sign 与 verify 用同一个错误规则时，往返测试必然全绿，单测也全绿。






































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































- **A gate that fails when the machine gets FASTER is as broken as one that passes when it gets slower.** A floor above the measurement is accepted as a declared design point only if its source text carries both a design-point token and a `REPRODUCE` instruction; sm4-ctr's text derived its model and named the probe but never said "Reproduce", so a measurement 0.67% *better* than the floor produced `RESULT: FAIL … unexplained`. Put the requirement in the producer's own selftest (claim a design point ⇒ name a reproducer) so it is caught at the source, and never fix a failure like this by relaxing the classifier. Corollary: an observed floor must not be dressed as a design point — even the words "design-point" in a note make the consumer accept it silently (SP216, D-458).
- **The cost share decides whether micro-optimisation can still help; re-measure it after every kernel change.** Before SP212 the end-to-end implied cost sat ~9% *below* the isolated Keccak permutation, which the floor text read as "absorb is free". After `-funroll-loops` the permutation measures 493 ticks/perm while end-to-end implies 543-561, so absorb and hand-off now own 10-14% and the remaining ~6% to OpenSSL cannot be closed by permutation work — only by assembly, which conflicts with the pure-C99/MSVC contract. Close the direction on that arithmetic instead of trying another C spelling (SP215, D-459).
- **A parser that only compares what both sides happen to contain can never notice what it lost.** Both report consumers read the same markdown table and neither compared "the primitives the report says it measured" against "the rows actually parsed": rename one status word and sm4-ctr vanished while the floor gate still printed PASS; write `n/a` in a cpb cell (what a SKIP row looks like) and the relative-baseline check silently stopped guarding that primitive while reporting "7 primitive(s) within 8% of the accepted baseline". Coverage loss must be a hard failure in the consumer, not a smaller pass — and when you add such a rule, give each judgement its own red mutation: my first extra-row case also tripped the missing-row rule, so deleting the extra check left it green (fake test) until the case made `extra` the only violation (SP217, D-460).
- **"Supported platform" means executed on that platform, and green is not enough — get the dispatch evidence.** Four cross targets (riscv64, loongarch64, ppc64le, mips64) were built by maincross but no stage ever ran their suites, so a broken VSX/LSX/MSA/RVV kernel could not fail anything. Run them under the arch's own qemu CPU model (`-cpu power9` / `la464` / `Loongson-3A4000` / `rv64,…,zkn`) and then read `digest_gate_matches_cpu`'s line: `isa_present=1` proves the emulated CPU really has the extension, and `auto=1` proves the dispatcher picked the hardware kernel; `ppc-sha` reporting `auto=0` is a documented contract (its single-stream entry does 4x redundant work), not a wiring gap. Exclude tests that cannot finish under emulation (SLH-DSA signing ~1e9 cycles) with the reason in the script, and fail closed when a build declares no emulator — otherwise binfmt_misc silently runs the tests with a default CPU (SP218, D-461).
- **A fix verified on one compiler is not a fix.** The repo's clang stage had never been green: `-Wunused-function`, `-Wsign-conversion`, six missing trailing newlines, sixteen `-Wcast-align` casts and three variable intrinsics immediates. Worse, my `unsigned` spelling for `_mm512_slli_epi16` turned clang green and broke **GCC** — the same intrinsic takes `int` in GCC's header and `unsigned int` in clang's, so no single spelling satisfies both under `-Wsign-conversion -Werror`: dispatch on the compiler. Two transferable rules: a `-Wcast-align` on code that already uses `loadu`/`storeu` is a *cast* complaint (route through `void *`), and "mutation did not compile" inside a gate's negative controls usually means the build itself is broken — check the build before blaming the control (SP219, D-462).
- **A measurement whose second half runs slower will fail its own control; fix the order, not the threshold.** The self-comparison control in `test_constant_time` failed 3/3 on clang and passed 3/3 on GCC because the slot measured *second* was systematically 0.6% slower. Alternating which slot goes first (with an even inner count so both get half the first positions) removes the bias; widening the tolerance would have hidden a real methodology problem. And when running mutations, snapshot the *post-fix* state as the restore baseline and verify it by sha256 — my first script restored from a pre-fix snapshot and quietly rolled the repairs back, leaving both trees red (SP219, D-463).
- **Anything injected at link time must be inherited by whoever links it.** `check-doc-snippets.sh` compiled each documentation snippet with plain `gcc` against `libaead.a`; in the ASan/UBSan tree that archive needs the sanitizer runtime at link time, so every snippet died with `undefined reference to __asan_report_load1` and the CTest entry read as "the docs are broken" — the leg had never passed. Take the flags from the build itself (`FLAGS =` in build.ninja, `flags.make` otherwise) instead of copying CMakeLists, and propagate only the ABI-level ones. Two traps worth remembering: under `set -euo pipefail` a bare `VAR=$(grep …)` aborts the whole script when the pattern misses (the release tree printed nothing and exited 1 — the sanitizer tree, where the grep matched, looked fine), so probe with `|| true`; and never validate such a change on only the leg you were fixing (SP220, D-464).
- **A batch of SIGHUP is not a test verdict.** Eight heavy tests (pq_slhdsa, tls13_enhance, doc_snippets, constant_time, …) died with SIGHUP under `ctest -j8` in the sanitizer tree, and all eight passed 100% when run individually in the foreground; the aarch64 run earlier showed the same pattern, which I had only guessed was "resource contention". When signals cluster on the heaviest tests, suspect the execution environment (background/no-tty batching, concurrency, timeout delivery) before the code under test — and when counting pass rates, state explicitly how the individually-verified tests are counted (SP220, D-465).
- **Check the configured trees on disk, not the list you remember.** After adding emulated execution for four cross targets I missed **arm32**, even though `build-deliver-arm32` already carried `CMAKE_CROSSCOMPILING_EMULATOR = qemu-arm;-L;/usr/arm-linux-gnueabihf` and its sysroot was installed: 184 ARM objects (`aes_ce`, `ghash_pmull`, `pq_mlkem_neon`) that had never run. Enumerate `build-deliver-*` and treat "the toolchain already names an emulator" as proof that a run was intended. And prove the kernels actually ran from two things — the object files present in the tree plus the dispatch gate's line (`shani -> armce (auto=1)`), not from a green suite alone (`sp4_*` is not even registered on arm32) (SP221, D-466).
- **Do not "fix" a configuration the project never defined.** `gcc -m32` worked here, so I configured a 32-bit x86 tree; it reported `processor='x86_64'` while compiling 32-bit, i.e. the arch macro and the word size contradicted each other. That is an undefined configuration, not a product defect: I removed the tree and did not add arch-detection hacks to accommodate it. Stop and record why, or the next round will try it again (SP221, D-467).
- **Inventory the unverified surface from disk, not from the stage list.** Pairing every `CMakeCache.txt` with `Testing/Temporary/LastTest.log` showed ten configured trees that had never been executed, and the most important was `build-sve2`: CMakeLists says calling `aead_arm_sve2_*` on a CPU without SVE2 faults, so that tree exists only to prove the SVE2 kernel is correct and its gate holds — and it had never run. Variant trees (different `-march`, hardware-off, single-algorithm) carry the "what happens when the capability is absent" assertions and deserve the same attention as the mainstream ones. Before running one, check whether the toolchain names a CPU model: SVE2 needs `-cpu max`, and the default would produce a false negative. Keep such variants as documented on-demand runs instead of stages — a stage that depends on one CPU model is no longer a general regression (SP222, D-468).
- **Read what a `*_NO_*` test macro actually does before assuming it hides a capability.** `AEAD_ZKN_NO_CPUINFO` / `AEAD_RVV_NO_CPUINFO` / `AEAD_LASX_NO_HWCAP` take the "no runtime probe available; trust the build ISA" branch, i.e. they force the ISA kernel to *run* under emulation so it can be checked against a reference — the opposite of disabling it. Proof of "the kernel really ran" is the credit line (`sp9_credit <slot> gate=1 d_best>=1 d_soft=0`), not matching bytes. To exercise the absent-capability axis, change the CPU model instead: `qemu-riscv64 -cpu rv64` (no Zkn) prints `isa_present=0` and dispatches to soft with no SIGILL, while the same binary with `zkn=true` picks the kernel (SP223, D-469).
- **Only a test that really executes the kernel can expose a lying capability probe — and an unobservable mutation is an environment limit, not a verdict.** Making the LoongArch dispatch ignore its gate survived because qemu's la464 advertises LASX, so this host has no "gate closed" case at all; making `aead_riscv_zkn_available()` claim every Zkn bit and running on `-cpu rv64` produced `Illegal instruction (core dumped)` (rc=132) and rc=0 after restore. Check observability before declaring a test inadequate, and prefer KATs over dispatch-selection checks for this class, since a probe that is both the expectation and the fact can hide its own lie. The same pass also exposed a stale comment ("qemu-loongarch64 does not advertise LASX") that the measurement disproved — corrected in place (SP223, D-470).
- **The kernel fingerprint hashes file bytes, so editing a comment invalidates it and turns `perf_floor_headroom` red on every tree.** Correcting one comment in `src/sp4/loongarch64_lasx.c` made the loongarch tree report "the report is stale" — and because that test is registered in all ten trees, it looks like a mass regression while it is the designed freshness check. After touching anything under `src/` or `include/` (comments and whitespace included) regenerate the report with `scripts/perf-floor-gate.sh --build-dir build-deliver --allow-known-gap`; then confirm `SUMMARY: PASS`. Verified this round: regeneration gave negative 3/3 and performance 8/8, and all ten trees (arm32, riscv64, ppc64le, mips64, aarch64, s390x, sve2, rv-rvv-nocpu, rv-zkn-nocpu, la-lasx-nohw) passed `perf_floor_headroom`, with the main trees at 121/121, 120/120 and clang 121/121 (SP223, D-471).
- **A tier that never wins auto-selection has no test coverage at all, and "the KAT passes" says nothing about it.** Corrupting one SHA-256 round constant in `src/sp4/ppc64le_sha.c` left every ctest green, while the same KAT binary under `AEAD_DIGEST_BACKEND=ppc-sha` failed with `got == want`; ppc-sha is `auto=0` by contract (its single-stream entry does four times the work), so auto dispatch never selected it. The same blind spot existed on x86 for `avx512`, `blake2-avx2` and `md5-avx2` (all `auto=0`), while `riscv-zkn` (`auto=1`) already caught the mutation through the auto KAT. The fix runs the whole KAT binary with the tier forced — not `--filter`, which would skip recomputing every vector on that kernel — and asserts both directions: ISA present => tier selected; ISA absent => not selected. Mutations then went red on the new tests and green after restore on three architectures (SP225, D-472).
- **The AEAD/cipher side has no analogue of the digest side's auto=0 blind spot: every platform latches its own hardware backend.** Probing each tree's `libaead.a` with that tree's own cross compiler under its emulator gives `BEST=gfni` on x86 and `arm-ce`/`arm-ce`/`riscv64`/`ppc64le`/`s390x`/`mips64`/`loongarch` on the seven cross targets, with the backend compiled=1 and avail=1 throughout. `aead_cpu_pick_best()` (src/core/aead_cpu.c:640-655) lists every backend, so no extra forced-backend case is needed here — unlike the digest tiers where ppc-sha, avx512, blake2-avx2 and md5-avx2 never win auto (SP225, D-472).
- **Standalone gates need re-verification after source changes, and their recorded self-hashes are the cheap first check.** After eight rounds of src/tests edits, all four recorded gate hashes still matched (verify-isa-flags 7fa34c53, perf-floor-gate 0b5db9d8, assert-floor-headroom 65b5fac1, assert-relative-baseline 6a88be8d), and re-running the source-dependent ones held: verify-isa-flags PASS, check-doc-snippets 11/9/0, perf-floor --selftest 56/56, qemu-cross-suite --selftest 7/7, check-missing 0, digest-ship-check 11 TUs 0/0. `qemu-sigill-selftest.sh` is a demonstration, not a gate — it exits 0 and its section-3 FAIL is the backend verifier correctly catching a deliberately AES-compiled probe (SP227).
- **Proving a kernel is executed and proving its output is checked need two different mutations.** On s390x KIMD-SHA512, changing the CPACF block length (`nblocks*128u` -> `nblocks*64u`) makes qemu raise SIGILL (rc=132) inside `digest_sha2_fips180` — that proves the kernel is really called, but says nothing about whether the KAT would notice a wrong digest. Adding `state[0] ^= 1u;` after the KIMD call instead corrupts the result silently: the binary returns rc=1 naming exactly the multi-block SHA-512 cases (`digest_sha2_fips180` 4 checks, `digest_sha2_long_message` 4, `digest_million_a` 1) and ctest reports `digest_kat_s390x-kimd-sha512` Failed. Both mutants compiled with zero diagnostics and were restored byte-identically; the tree's digest suite is 26/26 green again (SP228, D-476).
- **A Debug build can be red for three independent reasons, and the first is a compiler-header artefact rather than project code.** Rebuilding the stale Debug trees (LastTest from 10-28) showed `build-ssl3-debug` could not even compile: `rc2_body.inc` tripped `-Wsign-conversion` from GCC 13's own `<avx512fintrin.h>` (`__mmask16 __mask = 0xFFFF`), which a minimal TU reproduces at -O0 and not at -O1/O2/O3. Suppressed per-file, Debug-only, so Release keeps the full check. Never assume a warning located in `src/` is the project's fault — reproduce it minimally first (SP229).
- **The "SIGHUP batch artifact" was not inherent to qemu or parallel ctest — it was the background job never leaving the session.** Across repeated runs of the same tree the failing set changed every time and always clustered in the first ~8 tests, i.e. exactly when the next tool call landed. `nohup cmd &` only changes SIGHUP's default disposition; the job stays in the current WSL login session and gets SIGHUP when that session is torn down. Launching with `setsid nohup cmd < /dev/null > log 2>&1 &` gave **zero** SIGHUP over 2.5 minutes of the same call cadence (same tree, same -j8), where the previous runs produced 8-9 each time. Diagnostic rule: a failure set that drifts with launch timing is a launch artefact, not a defect; and "it passes when run individually" only proves it did not run at the moment the session died (SP229, D-478; supersedes the D-464 verdict).
- **Every ctest invocation overwrites `Testing/Temporary/LastTest.log` — `ctest -N`, `ctest -R <one test>` and `--rerun-failed` all leave only the LAST call behind.** Writing a tree-coverage gate showed a fixture whose log clearly contained `1/1 Test: t1 ... Passed` being reported as never-run; inspecting it revealed an empty `Start/End testing` wrapper timestamped at the gate's own run. The same mechanism explains several trees' LastTest logs all showing the same minute with zero records — my own enumeration scripts ran `ctest -N` in every tree. Any "has this tree been run?" check must back up and restore the log around its own ctest calls, and must distinguish GAP (0 records) from PARTIAL (some) from OK (all); the log line shape is `N/M Test: <name>`, not the console's `Test #N:` (SP230, D-479).
- **All five `scripts/probes/` probes compile and run today, and the floor-model text they support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — exactly the "both floors share one design point" claim. sm4-ctr-floor-probe measured 9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).
- **A gate that prints "executed in full" must exit non-zero when the last record is partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that applies only when there are no gaps. Two rules fell out of the mutation round: the selftest must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and each branch needs its own fixture, because a GAP present in the shared fixture means the partial branch never executes and a mutant there survives (SP240, D-495).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **Two counting traps that produce false gaps in a test-coverage sweep: `build/` is a documents directory, and binary names are not ctest names.** Scanning only `build/` suggested `sp4_*` had never run, when in fact all three sp4 tests are recorded in 12 SP4 trees — the real trees are `build*`. And `test_aead_net` is registered as `net_echo`, while `digest_gate_${_tier}` / `digest_kat_${_ktier}` are CMake variable references whose real binary is `test_digest_kat`; `.c.o.d` build by-products also match `-name 'test_*'` and must be rejected by ELF magic (same criterion as the qemu-matrix discovery fix, D-490) (SP238).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **Two counting traps that produce false gaps in a test-coverage sweep: `build/` is a documents directory, and binary names are not ctest names.** Scanning only `build/` suggested `sp4_*` had never run, when in fact all three sp4 tests are recorded in 12 SP4 trees — the real trees are `build*`. And `test_aead_net` is registered as `net_echo`, while `digest_gate_${_tier}` / `digest_kat_${_ktier}` are CMake variable references whose real binary is `test_digest_kat`; `.c.o.d` build by-products also match `-name 'test_*'` and must be rejected by ELF magic (same criterion as the qemu-matrix discovery fix, D-490) (SP238).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **Sweeping `scripts/` for execution evidence found 15 of 79 scripts never run; the independent verification gates among them were `aead-mutation.sh`, `digest-mutation.sh`, `cross-arch-identity.sh`, `build-perf-usability.sh` and `test-async-usability.sh`.** Running the two mutation gates for the first time immediately exposed two defects, which is the strongest argument for this kind of sweep: gates that never run hide their own rot. Classification must separate *independent gates* (zero inbound references) from *helpers* (invoked indirectly, so their absence from the logs is expected) — of the 15, only 5 were real gates (SP234).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Scan every benchmark for `strtoul(argv[i], NULL, 10)` and test each one with `-1`, `0`, non-numeric, and trailing garbage.** `bench_ed25519 -1` spun forever (ULONG_MAX iterations → TIMEOUT); `notanumber`/`0` ran **zero** iterations silently; `bench_digest -1` printed "out of memory"; both silently truncated `65536x` to 65536. A NULL end pointer plus an unchecked sign turns a typo into a hang or a silent no-op. Each numeric argument needs all four rejections (no-digits / trailing garbage / zero / leading minus) — the same shape as SP254's `parse_positive` (SP255, D-528).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Assertions about an optimized object must be guarded by `__OPTIMIZE__`, or Debug builds stay red with failures that look like regressions.** `gcm_fused_spills` asserts 300..800 zmm instructions and <= 63 spills (the kernel measures 1369 / 912 at -O0); `bench_basis` asserts a whole-call ratio below 1.0 against OpenSSL, which cannot hold at -O0. After guarding both, the Debug trees are green (ssl3-debug 124/124, c0-debug 121/121) while Release keeps the assertions live — verified by mutating the ceiling to 1, which fails Release (rc=8) and passes Debug (SP229).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **"Complete record" and "complete suite" are different: a suite may deliberately exclude tests, and the coverage gate must not call that a partial run.** `qemu-cross-suite.sh` excludes `pq_slhdsa` (SLH-DSA signing is ~1e9 cycles and cannot finish under qemu-user), so three cross trees showed records one short of registered (100/101, 99/100, 102/103) and the PARTIAL rule fired on a designed gap. Fix: the suite writes `Testing/Temporary/excluded-tests.txt` (names + reason), and the gate compares **by name** — registered names minus recorded names = shortfall, and every shortfall name must appear in the exclusion list or the tree is still PARTIAL. Name comparison, not count subtraction: a count-based rule lets a wrong exclusion list silently widen the verdict (SP245, D-507).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **Protection logic written at each call site makes "it was actually called" an untestable property — collapse it into one wrapper and drive that wrapper with a stub.** SP244's first version put `lasttest_backup`/`lasttest_restore` at all three ctest call sites; a mutant that deleted those calls (the pre-fix behaviour) survived all five selftests, because they only exercised the helpers directly. Wrapping the call in `run_ctest_preserving()` turned the property into a single function's property: the selftest now drives the wrapper with a stub ctest that rewrites LastTest.log, and asserts the log is byte-identical afterwards. After the change `grep 'cd "$BUILD" && ctest'` finds exactly one site, so a bypass mutant is structurally impossible (SP244, D-504).
- **A wrapper that redirects a command's output to a log silently breaks any caller piping its stdout.** `run_ctest_preserving() { ... ctest "$@" >"$log"; }` left `AVAILABLE_TESTS=$(run_ctest_preserving ... | sed -n ...)` reading nothing, so all ten suites were judged "not registered" and the gate flipped from PASS to FAIL (10 skips) with no error. Use `tee` (log + stdout) when callers may pipe, and move the verbose decision to the call site (`>/dev/null` on the outside) so the wrapper has one job. When a gate goes from PASS to "N skips", check the stdout-dependent assignments first (SP244, D-505).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **"auto" is not a backend name when the dispatcher's choice varies per algorithm — and the label must come from an observable source, not from the caller's wording.** perf-floor-gate labelled digest rows `auto(norm)` while x86 rows named `gfni`/`avx512`; on the digest side `auto` resolves to `avx2` for SHA-512, `bmi` for SHA3/SHAKE and `soft` for BLAKE2b, with three `auto=0` tiers in the table, so the label did not say which path ran (violating the doc's own §1.9). Read the selection from the dispatch test's log (`dispatch: <alg> -> <tier>`), and when the log is absent fall back to `auto` **and say so** rather than inventing a tier (SP243, D-501).
- **Never assume field positions in `ctest -V` output — every test line carries a source-line number prefix.** Parsing `dispatch: SHA-512 -> avx2` with `$1 == "dispatch:" && $2 == key` matched nothing, because the real line is `75: dispatch: SHA-512     -> avx2` and `$1` is `75:`. Locate the substring (`index()`) instead of trusting field offsets, and make the selftest fixture reproduce the real format including the prefix — otherwise the test exercises a shape production never emits (SP243, D-502).
- **`printf 'a\n' 'b\n' 'c\n' > f` writes only the first line — a format string with one conversion consumes one argument.** A selftest fixture built that way contained one line while three assertions ran, so two of them tested nothing and the selftest failed for the wrong reason. One `printf` per line (or `printf '%s\n' "a" "b" "c"`), and verify the fixture's own line count before trusting a red selftest — suspect the fixture first (SP243, D-503).
- **A rule added to a document must come with an executable check, or it is decoration — and its first application is where you will get the facts wrong.** Adding "name the backend you measured" to `docs/performance.md` §1.9, I filled in section 5's digest table from memory (SHA3→`sha3_avx512`, BLAKE2→`blake2-avx2`); `AEAD_TEST_VERBOSE=1 test_digest_dispatch` shows SHA3/SHAKE→`bmi` and BLAKE2→`soft`. Rules: never transcribe a measured value from recollection — run the probe at the moment of writing; attach a check that compares the doc against the measured output; and prove the rule is load-bearing by mutating one entry (MD5→`soft`) and seeing the check catch it, plus confirming the numbers actually move with the backend (SHA-256 auto 1.0521 vs soft 6.2588 cpb) (SP242, D-499).
- **Write a general rule in the methodology section, not in the subsection where you found the problem — then scan backwards for every object it governs.** Recording "benchmarks must name their backend" inside section 9 left `bench_digest` (§7.2) and the §5 digest table non-compliant. After promoting it to §1.9, the sweep found: §3/§4 inherit §2's "Best backend = gfni" line, §5 needed its own measured list, §7.2 needed the `AEAD_DIGEST_BACKEND=<tier>` switch. Each governed object must either carry the declaration or name the clause it inherits (SP242, D-500).
- **A performance table that does not name the backend it measured silently tracks whatever the library latched, and becomes wrong the day the dispatcher changes.** `docs/performance.md` section 9 claimed the Phase 10 legacy ciphers were 1.6-15.8x *slower* than OpenSSL; a fair probe (both sides build their context outside the timed region) measures **0.05-0.10x, i.e. faster**, byte-exact, at 8 KiB and 64 KiB. `AEAD_FORCE_BACKEND=soft` reproduces the old ordering (Camellia 19.9-21.2, ARIA 68.4-68.6, 3DES 138-143 cpb) while `auto` latches gfni (1.01/0.61), and re-running the same probe against the 2026-10-23 `libaead.a` reproduces the old table exactly (3.55x/5.73x/12.27x slower) — proof the table measured a superseded library. Neither benchmark harness sets `AEAD_FORCE_BACKEND`, and the old one built a fresh OpenSSL context *inside* the timed region while our side reused a pre-built schedule. Rules: state the backend in the table heading, make the reproduce command switchable (`AEAD_FORCE_BACKEND=soft|gfni`), time the same operation on both sides, and use an old `libaead.a` to decide whether a table has expired (SP241, D-497).
- **When auditing a documented toolchain, reproduce the script's own selection logic — `command -v <tool>` compares against the wrong install.** I reported `VERIFICATION_BUILD.md`'s MSVC claim as stale (19.51.36257 at `...\18\BuildTools\...`) after reading the version from the `cl.exe` on `PATH`, which was 19.44.35229 from `2022\Enterprise`. Both installs exist on this machine; `vswhere -latest` selects `18\BuildTools`, whose cl.exe **is** 19.51.36257, and the documented vcvars path exists. The doc was correct and my edit was reverted. Rule: if a script locates its toolchain via `vswhere`/a candidate list, audit the claim by running that same selection, not by resolving the tool name; and before reporting a mismatch, confirm both sides are the same install (SP241, D-496).
- **A reproduce script that does not delete its previous binary turns a compile failure into 'it ran the old library'.** `bench_ratio.sh` linked `.opencode/tmp/b-full/libaead.a` — a file no script ever creates — so the documented command died at link time. After adding a fail-closed missing-library guard, a mutant that deleted the guard still exited 0: the stale `$OUT/p` from the previous run was executed instead. `rm -f "$OUT/p"` before compiling makes the failure path distinguishable; verify by pointing the library at a directory (compile must fail) and asserting the stale binary did not run (SP241, D-498).
- **`local rc=$?` captures the `local` builtin's own status, which is 0 — so every failure branch guarded by it is unreachable.** `run_stage` in `build-all.sh` reported failed stages as `(rc=0)`, and nine sites in the TLS interop gates (`tls12-interop.sh` x7, `tls13-interop.sh` x2, `tls12-resume-interop.sh` x1 with `${PIPESTATUS[1]}`) treated a non-zero client exit as success, so the handshake-failure branches could never fire. Write `rc=$?` (no `local`), or `local rc; rc=$?`. Sweep with `grep -rn 'local rc='` and check whether the right-hand side is a capture (`$?`, `${PIPESTATUS[n]}`) or a plain declaration (SP240, D-494).
- **A gate that prints "executed in full" must exit non-zero when the last record is partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that applies only when there are no gaps. Two rules fell out of the mutation round: the selftest must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and each branch needs its own fixture, because a GAP present in the shared fixture means the partial branch never executes and a mutant there survives (SP240, D-495).
- **All five `scripts/probes/` probes compile and run today, and the floor-model text they support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — exactly the "both floors share one design point" claim. sm4-ctr-floor-probe measured 9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).
- **`scripts/probes/sm4-round-cost-probe.c` requires `-mavx512vl` (`_mm_rol_epi32` is an AVX-512VL intrinsic); building without it fails with "target specific option mismatch" and a stale binary in `.opencode/tmp/` silently runs instead.** The probe's own header documents this (D-317 family, hit before as SP196). When a probe fails to build, check its header for the documented flags before improvising — and never trust a run whose binary you did not just rebuild (SP239).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **Two counting traps that produce false gaps in a test-coverage sweep: `build/` is a documents directory, and binary names are not ctest names.** Scanning only `build/` suggested `sp4_*` had never run, when in fact all three sp4 tests are recorded in 12 SP4 trees — the real trees are `build*`. And `test_aead_net` is registered as `net_echo`, while `digest_gate_${_tier}` / `digest_kat_${_ktier}` are CMake variable references whose real binary is `test_digest_kat`; `.c.o.d` build by-products also match `-name 'test_*'` and must be rejected by ELF magic (same criterion as the qemu-matrix discovery fix, D-490) (SP238).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **A coverage gate's value is exactly its ability to say "this tree's last run was incomplete".** PARTIAL is not a failure by design (only GAP fails), because a later `ctest -R`/`-N` legitimately rewrites LastTest.log; but a gate that has reported 16 PARTIAL for a long time is a gate nobody trusts. Once every tree has a complete record, the gate output becomes a genuine execution-coverage claim that `build-all.sh` stage 13 can stand behind (SP237, D-479).
- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including `--quick` (a tree silently ceasing to be executed is exactly the regression nothing else sees), with `--no-tree-coverage` as the explicit opt-out (SP236).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **"No accelerated backend available" is a skip condition, not an assertion failure.** `test_aead_gcm`'s fused-size-gate test asserted the key's backend is not soft after forcing AUTO; on CPUs without AES-NI/VAES the library correctly falls back to soft, so the assertion failed on qemu64/Nehalem. Treating an unsupported environment as a defect hides real failures. Skip with a printed reason instead; verify the accelerated path still runs by confirming 0 skips natively (SP236, D-491).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **Sweeping `scripts/` for execution evidence found 15 of 79 scripts never run; the independent verification gates among them were `aead-mutation.sh`, `digest-mutation.sh`, `cross-arch-identity.sh`, `build-perf-usability.sh` and `test-async-usability.sh`.** Running the two mutation gates for the first time immediately exposed two defects, which is the strongest argument for this kind of sweep: gates that never run hide their own rot. Classification must separate *independent gates* (zero inbound references) from *helpers* (invoked indirectly, so their absence from the logs is expected) — of the 15, only 5 were real gates (SP234).
- **A `/tmp`-violation scan must cover three forms: literal paths, `${TMPDIR:-...}` fallbacks, and bare `mktemp`/`mktemp -d`.** The earlier sweep matched only the first two and reported "no real /tmp references left" while 8 scripts still wrote into WSL `/tmp` via parameterless `mktemp`. The converse also matters: `mktemp "$dir/.restore.XXXXXX"` where `$dir` is already inside the repository is not a violation — do not flag on the presence of `mktemp` alone (SP234, D-483).
- **Mutation anchors are source-text couplings and go silently stale when the source is refactored.** `digest-mutation.sh`'s MD5 mutation targeted a rotation-constant table that `src/soft/md5_soft.c` no longer contains (rounds are unrolled into `AEAD_MD5_S(F,a,b,c,d,k,s,rot)` calls), so the anchor matched 0 times and that mutation had never executed. Pick a *unique* anchor line and re-derive it after any refactor of the mutated file; the gate correctly distinguished "anchor not found" from "mutation not detected" and failed closed (SP234, D-484).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **A byte-diff gate is only meaningful if the generator derives its output rather than echoing the committed file.** For `tls_legacy_vectors.h` / `sp5_tls_vectors.h` every field is derivable from fixed inputs, so a fresh generator can be proven correct by reproducing them exactly; the oracle-generated headers, by contrast, contain real handshake randomness and must only be structure-checked (the gate writes the regeneration next to the committed file and never diffs it). When a gate demands byte equality from a generator, first confirm the committed data is actually deterministic — if it embeds captured randomness the gate can never pass (SP233).
- **TLS 1.3 has no 48-byte master_secret: the oracle captures the exporter secret, whose length is the suite digest size.** `sp5_tls_oracle.h` stores `sp5_tls13_*_secret[32]` versus `sp5_tls12_*_secret[48]`, so a validator that hard-codes 48 rejects valid TLS 1.3 output. Length-check per version, not per field name (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **The `scripts/ed25519/*.sh` probes defaulted to `$ROOT/build`, which is a documents directory (ACCEPTANCE.md, AUDIT-*.md), not a CMake build tree** — so they failed at link time with `cannot find /mnt/f/AEAD/build/libaead.a`. The default is now `$ROOT/build-deliver`; `ct_negative_control.sh` then runs to EXIT=0 and its negative control genuinely detects the injected branch leak (`rounds flagged: 5/5`, FAILED). A default path is not validated by the directory existing — it is validated by the required artifact existing inside it (SP232, D-482).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **`set_source_files_properties(src PROPERTIES COMPILE_OPTIONS opt)` REPLACES the property; it does not append.** Using it to add `-Wno-sign-conversion` silently deleted `-mavx512f` from the RC2 translation units, surfacing as 35 `-Werror=psabi` / "target specific option mismatch" errors. The pre-existing SP4 suppression block had the same latent trap (harmless only because those files carry no per-file ISA options). Added `aead_append_file_option()` to read-then-append, used it in both places, and proved the ISA options still apply with `verify-isa-flags.sh` (SP229).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **When auditing a documented toolchain, reproduce the script's own selection logic — `command -v <tool>` compares against the wrong install.** I reported `VERIFICATION_BUILD.md`'s MSVC claim as stale (19.51.36257 at `...\18\BuildTools\...`) after reading the version from the `cl.exe` on `PATH`, which was 19.44.35229 from `2022\Enterprise`. Both installs exist on this machine; `vswhere -latest` selects `18\BuildTools`, whose cl.exe **is** 19.51.36257, and the documented vcvars path exists. The doc was correct and my edit was reverted. Rule: if a script locates its toolchain via `vswhere`/a candidate list, audit the claim by running that same selection, not by resolving the tool name; and before reporting a mismatch, confirm both sides are the same install (SP241, D-496).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A gate that prints "executed in full" must exit non-zero when the last record is partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that applies only when there are no gaps. Two rules fell out of the mutation round: the selftest must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and each branch needs its own fixture, because a GAP present in the shared fixture means the partial branch never executes and a mutant there survives (SP240, D-495).
- **All five `scripts/probes/` probes compile and run today, and the floor-model text they support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — exactly the "both floors share one design point" claim. sm4-ctr-floor-probe measured 9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Assertions about an optimized object must be guarded by `__OPTIMIZE__`, or Debug builds stay red with failures that look like regressions.** `gcm_fused_spills` asserts 300..800 zmm instructions and <= 63 spills (the kernel measures 1369 / 912 at -O0); `bench_basis` asserts a whole-call ratio below 1.0 against OpenSSL, which cannot hold at -O0. After guarding both, the Debug trees are green (ssl3-debug 124/124, c0-debug 121/121) while Release keeps the assertions live — verified by mutating the ceiling to 1, which fails Release (rc=8) and passes Debug (SP229).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A comment that contradicts the measured dispatch is a defect even when the behaviour is correct.** `src/core/aead_digest_internal.h` said MD5_AVX2's "single-stream entry point is a scalar fallback" and "Nothing selects this id today", while the auto dispatch log reads `MD5 -> md5-avx2` and `digest_auto_selection_liveness` asserts exactly that; `digest_api.c` documents the register-resident single-stream kernel. Corrected the comment to match measurement, behaviour untouched. When a kernel file exists, check the wiring and the tests before trusting any "nothing selects it" claim (SP226).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **The `scripts/ed25519/*.sh` probes defaulted to `$ROOT/build`, which is a documents directory (ACCEPTANCE.md, AUDIT-*.md), not a CMake build tree** — so they failed at link time with `cannot find /mnt/f/AEAD/build/libaead.a`. The default is now `$ROOT/build-deliver`; `ct_negative_control.sh` then runs to EXIT=0 and its negative control genuinely detects the injected branch leak (`rounds flagged: 5/5`, FAILED). A default path is not validated by the directory existing — it is validated by the required artifact existing inside it (SP232, D-482).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **`scripts/check-tree-coverage.sh` turns "every configured tree has been executed" into a mutation-tested gate.** Four fixture trees cover NOTESTS (0 registered — a bench-only tree is not a gap), GAP (no log / 0 records), PARTIAL (fewer records than registered — a later partial ctest call replaced the full-run record) and OK, plus a mutation that empties a healthy log and must flip it to GAP. Real run: 29 test-bearing trees, 0 gaps, 16 partial (their full-suite evidence lives in `build/*.log`, not in LastTest.log) (SP230).
- **`set_source_files_properties(src PROPERTIES COMPILE_OPTIONS opt)` REPLACES the property; it does not append.** Using it to add `-Wno-sign-conversion` silently deleted `-mavx512f` from the RC2 translation units, surfacing as 35 `-Werror=psabi` / "target specific option mismatch" errors. The pre-existing SP4 suppression block had the same latent trap (harmless only because those files carry no per-file ISA options). Added `aead_append_file_option()` to read-then-append, used it in both places, and proved the ISA options still apply with `verify-isa-flags.sh` (SP229).
- **Assertions about an optimized object must be guarded by `__OPTIMIZE__`, or Debug builds stay red with failures that look like regressions.** `gcm_fused_spills` asserts 300..800 zmm instructions and <= 63 spills (the kernel measures 1369 / 912 at -O0); `bench_basis` asserts a whole-call ratio below 1.0 against OpenSSL, which cannot hold at -O0. After guarding both, the Debug trees are green (ssl3-debug 124/124, c0-debug 121/121) while Release keeps the assertions live — verified by mutating the ceiling to 1, which fails Release (rc=8) and passes Debug (SP229).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A comment that contradicts the measured dispatch is a defect even when the behaviour is correct.** `src/core/aead_digest_internal.h` said MD5_AVX2's "single-stream entry point is a scalar fallback" and "Nothing selects this id today", while the auto dispatch log reads `MD5 -> md5-avx2` and `digest_auto_selection_liveness` asserts exactly that; `digest_api.c` documents the register-resident single-stream kernel. Corrected the comment to match measurement, behaviour untouched. When a kernel file exists, check the wiring and the tests before trusting any "nothing selects it" claim (SP226).
- **`ctest -R <name>` returns rc=0 when nothing matches, so it can fake a green mutation result.** The test-case name from `AEAD_TEST(x)` is not a ctest entry; the entry was `digest_dispatch`. A first mutation run therefore reported the mutant as surviving when nothing had run at all. Treat "No tests were found" as an error, and always report which ctest entry and which case produced the verdict (SP226, D-474).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **A coverage gate's value is exactly its ability to say "this tree's last run was incomplete".** PARTIAL is not a failure by design (only GAP fails), because a later `ctest -R`/`-N` legitimately rewrites LastTest.log; but a gate that has reported 16 PARTIAL for a long time is a gate nobody trusts. Once every tree has a complete record, the gate output becomes a genuine execution-coverage claim that `build-all.sh` stage 13 can stand behind (SP237, D-479).
- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including `--quick` (a tree silently ceasing to be executed is exactly the regression nothing else sees), with `--no-tree-coverage` as the explicit opt-out (SP236).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **Sweeping `scripts/` for execution evidence found 15 of 79 scripts never run; the independent verification gates among them were `aead-mutation.sh`, `digest-mutation.sh`, `cross-arch-identity.sh`, `build-perf-usability.sh` and `test-async-usability.sh`.** Running the two mutation gates for the first time immediately exposed two defects, which is the strongest argument for this kind of sweep: gates that never run hide their own rot. Classification must separate *independent gates* (zero inbound references) from *helpers* (invoked indirectly, so their absence from the logs is expected) — of the 15, only 5 were real gates (SP234).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A rule added to a document must come with an executable check, or it is decoration — and its first application is where you will get the facts wrong.** Adding "name the backend you measured" to `docs/performance.md` §1.9, I filled in section 5's digest table from memory (SHA3→`sha3_avx512`, BLAKE2→`blake2-avx2`); `AEAD_TEST_VERBOSE=1 test_digest_dispatch` shows SHA3/SHAKE→`bmi` and BLAKE2→`soft`. Rules: never transcribe a measured value from recollection — run the probe at the moment of writing; attach a check that compares the doc against the measured output; and prove the rule is load-bearing by mutating one entry (MD5→`soft`) and seeing the check catch it, plus confirming the numbers actually move with the backend (SHA-256 auto 1.0521 vs soft 6.2588 cpb) (SP242, D-499).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A performance table that does not name the backend it measured silently tracks whatever the library latched, and becomes wrong the day the dispatcher changes.** `docs/performance.md` section 9 claimed the Phase 10 legacy ciphers were 1.6-15.8x *slower* than OpenSSL; a fair probe (both sides build their context outside the timed region) measures **0.05-0.10x, i.e. faster**, byte-exact, at 8 KiB and 64 KiB. `AEAD_FORCE_BACKEND=soft` reproduces the old ordering (Camellia 19.9-21.2, ARIA 68.4-68.6, 3DES 138-143 cpb) while `auto` latches gfni (1.01/0.61), and re-running the same probe against the 2026-10-23 `libaead.a` reproduces the old table exactly (3.55x/5.73x/12.27x slower) — proof the table measured a superseded library. Neither benchmark harness sets `AEAD_FORCE_BACKEND`, and the old one built a fresh OpenSSL context *inside* the timed region while our side reused a pre-built schedule. Rules: state the backend in the table heading, make the reproduce command switchable (`AEAD_FORCE_BACKEND=soft|gfni`), time the same operation on both sides, and use an old `libaead.a` to decide whether a table has expired (SP241, D-497).
- **When auditing a documented toolchain, reproduce the script's own selection logic — `command -v <tool>` compares against the wrong install.** I reported `VERIFICATION_BUILD.md`'s MSVC claim as stale (19.51.36257 at `...\18\BuildTools\...`) after reading the version from the `cl.exe` on `PATH`, which was 19.44.35229 from `2022\Enterprise`. Both installs exist on this machine; `vswhere -latest` selects `18\BuildTools`, whose cl.exe **is** 19.51.36257, and the documented vcvars path exists. The doc was correct and my edit was reverted. Rule: if a script locates its toolchain via `vswhere`/a candidate list, audit the claim by running that same selection, not by resolving the tool name; and before reporting a mismatch, confirm both sides are the same install (SP241, D-496).
- **A reproduce script that does not delete its previous binary turns a compile failure into 'it ran the old library'.** `bench_ratio.sh` linked `.opencode/tmp/b-full/libaead.a` — a file no script ever creates — so the documented command died at link time. After adding a fail-closed missing-library guard, a mutant that deleted the guard still exited 0: the stale `$OUT/p` from the previous run was executed instead. `rm -f "$OUT/p"` before compiling makes the failure path distinguishable; verify by pointing the library at a directory (compile must fail) and asserting the stale binary did not run (SP241, D-498).
- **`local rc=$?` captures the `local` builtin's own status, which is 0 — so every failure branch guarded by it is unreachable.** `run_stage` in `build-all.sh` reported failed stages as `(rc=0)`, and nine sites in the TLS interop gates (`tls12-interop.sh` x7, `tls13-interop.sh` x2, `tls12-resume-interop.sh` x1 with `${PIPESTATUS[1]}`) treated a non-zero client exit as success, so the handshake-failure branches could never fire. Write `rc=$?` (no `local`), or `local rc; rc=$?`. Sweep with `grep -rn 'local rc='` and check whether the right-hand side is a capture (`$?`, `${PIPESTATUS[n]}`) or a plain declaration (SP240, D-494).
- **A gate that prints "executed in full" must exit non-zero when the last record is partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that applies only when there are no gaps. Two rules fell out of the mutation round: the selftest must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and each branch needs its own fixture, because a GAP present in the shared fixture means the partial branch never executes and a mutant there survives (SP240, D-495).
- **All five `scripts/probes/` probes compile and run today, and the floor-model text they support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — exactly the "both floors share one design point" claim. sm4-ctr-floor-probe measured 9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).
- **`scripts/probes/sm4-round-cost-probe.c` requires `-mavx512vl` (`_mm_rol_epi32` is an AVX-512VL intrinsic); building without it fails with "target specific option mismatch" and a stale binary in `.opencode/tmp/` silently runs instead.** The probe's own header documents this (D-317 family, hit before as SP196). When a probe fails to build, check its header for the documented flags before improvising — and never trust a run whose binary you did not just rebuild (SP239).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including `--quick` (a tree silently ceasing to be executed is exactly the regression nothing else sees), with `--no-tree-coverage` as the explicit opt-out (SP236).
- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including `--quick` (a tree silently ceasing to be executed is exactly the regression nothing else sees), with `--no-tree-coverage` as the explicit opt-out (SP236).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **"Complete record" and "complete suite" are different: a suite may deliberately exclude tests, and the coverage gate must not call that a partial run.** `qemu-cross-suite.sh` excludes `pq_slhdsa` (SLH-DSA signing is ~1e9 cycles and cannot finish under qemu-user), so three cross trees showed records one short of registered (100/101, 99/100, 102/103) and the PARTIAL rule fired on a designed gap. Fix: the suite writes `Testing/Temporary/excluded-tests.txt` (names + reason), and the gate compares **by name** — registered names minus recorded names = shortfall, and every shortfall name must appear in the exclusion list or the tree is still PARTIAL. Name comparison, not count subtraction: a count-based rule lets a wrong exclusion list silently widen the verdict (SP245, D-507).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **Protection logic written at each call site makes "it was actually called" an untestable property — collapse it into one wrapper and drive that wrapper with a stub.** SP244's first version put `lasttest_backup`/`lasttest_restore` at all three ctest call sites; a mutant that deleted those calls (the pre-fix behaviour) survived all five selftests, because they only exercised the helpers directly. Wrapping the call in `run_ctest_preserving()` turned the property into a single function's property: the selftest now drives the wrapper with a stub ctest that rewrites LastTest.log, and asserts the log is byte-identical afterwards. After the change `grep 'cd "$BUILD" && ctest'` finds exactly one site, so a bypass mutant is structurally impossible (SP244, D-504).
- **A wrapper that redirects a command's output to a log silently breaks any caller piping its stdout.** `run_ctest_preserving() { ... ctest "$@" >"$log"; }` left `AVAILABLE_TESTS=$(run_ctest_preserving ... | sed -n ...)` reading nothing, so all ten suites were judged "not registered" and the gate flipped from PASS to FAIL (10 skips) with no error. Use `tee` (log + stdout) when callers may pipe, and move the verbose decision to the call site (`>/dev/null` on the outside) so the wrapper has one job. When a gate goes from PASS to "N skips", check the stdout-dependent assignments first (SP244, D-505).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **A byte-diff gate is only meaningful if the generator derives its output rather than echoing the committed file.** For `tls_legacy_vectors.h` / `sp5_tls_vectors.h` every field is derivable from fixed inputs, so a fresh generator can be proven correct by reproducing them exactly; the oracle-generated headers, by contrast, contain real handshake randomness and must only be structure-checked (the gate writes the regeneration next to the committed file and never diffs it). When a gate demands byte equality from a generator, first confirm the committed data is actually deterministic — if it embeds captured randomness the gate can never pass (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **A performance table that does not name the backend it measured silently tracks whatever the library latched, and becomes wrong the day the dispatcher changes.** `docs/performance.md` section 9 claimed the Phase 10 legacy ciphers were 1.6-15.8x *slower* than OpenSSL; a fair probe (both sides build their context outside the timed region) measures **0.05-0.10x, i.e. faster**, byte-exact, at 8 KiB and 64 KiB. `AEAD_FORCE_BACKEND=soft` reproduces the old ordering (Camellia 19.9-21.2, ARIA 68.4-68.6, 3DES 138-143 cpb) while `auto` latches gfni (1.01/0.61), and re-running the same probe against the 2026-10-23 `libaead.a` reproduces the old table exactly (3.55x/5.73x/12.27x slower) — proof the table measured a superseded library. Neither benchmark harness sets `AEAD_FORCE_BACKEND`, and the old one built a fresh OpenSSL context *inside* the timed region while our side reused a pre-built schedule. Rules: state the backend in the table heading, make the reproduce command switchable (`AEAD_FORCE_BACKEND=soft|gfni`), time the same operation on both sides, and use an old `libaead.a` to decide whether a table has expired (SP241, D-497).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **A gate that prints "executed in full" must exit non-zero when the last record is partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that applies only when there are no gaps. Two rules fell out of the mutation round: the selftest must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and each branch needs its own fixture, because a GAP present in the shared fixture means the partial branch never executes and a mutant there survives (SP240, D-495).
- **All five `scripts/probes/` probes compile and run today, and the floor-model text they support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — exactly the "both floors share one design point" claim. sm4-ctr-floor-probe measured 9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **Test-layer execution coverage is now accounted for: 124 registered ctest names, 140 names with a LastTest record, and ZERO registered tests never executed.** The sweep covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is `net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that `tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; natively 4/4 in 4 s) (SP238).
- **Two counting traps that produce false gaps in a test-coverage sweep: `build/` is a documents directory, and binary names are not ctest names.** Scanning only `build/` suggested `sp4_*` had never run, when in fact all three sp4 tests are recorded in 12 SP4 trees — the real trees are `build*`. And `test_aead_net` is registered as `net_echo`, while `digest_gate_${_tier}` / `digest_kat_${_ktier}` are CMake variable references whose real binary is `test_digest_kat`; `.c.o.d` build by-products also match `-name 'test_*'` and must be rejected by ELF magic (same criterion as the qemu-matrix discovery fix, D-490) (SP238).
- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with `ctest -j4 --output-on-failure` (cross trees pick up their emulator from `CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with `100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to `build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — so the all-zero result is real, not a vacuous pass (SP237).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including `--quick` (a tree silently ceasing to be executed is exactly the regression nothing else sees), with `--no-tree-coverage` as the explicit opt-out (SP236).
- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native 33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red and restoring it turned them green (SP236, D-488).
- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called `aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models (whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively (tier=2, 9/9, 0 skips) (SP236, D-489).
- **"No accelerated backend available" is a skip condition, not an assertion failure.** `test_aead_gcm`'s fused-size-gate test asserted the key's backend is not soft after forcing AUTO; on CPUs without AES-NI/VAES the library correctly falls back to soft, so the assertion failed on qemu64/Nehalem. Treating an unsupported environment as a defect hides real failures. Skip with a printed reason instead; verify the accelerated path still runs by confirming 0 skips natively (SP236, D-491).
- **`test_constant_time` can fail intermittently inside the qemu matrix while passing reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed 8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the matrix is a separate process that cannot see it. A per-cell `flock` in the matrix serialises the test against itself yet still flakes under host load; eliminating it entirely would require either a quiet-period retry (risks masking a real leak) or a looser threshold (reduces detection power) — a verdict-rule change that needs a user decision (SP236, D-492).
- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon -mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate references must be traceable to a producer — convention-looking names like `build/<arch>` are the most dangerous (SP235, D-486).
- **A mutation on dead code is an invalid mutation and looks exactly like a toothless gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited `src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. When a mutation does not turn the test red, suspect the mutation before the gate (SP235, D-487).
- **Sweeping `scripts/` for execution evidence found 15 of 79 scripts never run; the independent verification gates among them were `aead-mutation.sh`, `digest-mutation.sh`, `cross-arch-identity.sh`, `build-perf-usability.sh` and `test-async-usability.sh`.** Running the two mutation gates for the first time immediately exposed two defects, which is the strongest argument for this kind of sweep: gates that never run hide their own rot. Classification must separate *independent gates* (zero inbound references) from *helpers* (invoked indirectly, so their absence from the logs is expected) — of the 15, only 5 were real gates (SP234).
- **A `/tmp`-violation scan must cover three forms: literal paths, `${TMPDIR:-...}` fallbacks, and bare `mktemp`/`mktemp -d`.** The earlier sweep matched only the first two and reported "no real /tmp references left" while 8 scripts still wrote into WSL `/tmp` via parameterless `mktemp`. The converse also matters: `mktemp "$dir/.restore.XXXXXX"` where `$dir` is already inside the repository is not a violation — do not flag on the presence of `mktemp` alone (SP234, D-483).
- **Mutation anchors are source-text couplings and go silently stale when the source is refactored.** `digest-mutation.sh`'s MD5 mutation targeted a rotation-constant table that `src/soft/md5_soft.c` no longer contains (rounds are unrolled into `AEAD_MD5_S(F,a,b,c,d,k,s,rot)` calls), so the anchor matched 0 times and that mutation had never executed. Pick a *unique* anchor line and re-derive it after any refactor of the mutated file; the gate correctly distinguished "anchor not found" from "mutation not detected" and failed closed (SP234, D-484).
- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without which every mode fails with `one-shot seal failed` because the buffers overflow). When a mutation red-proof is missing, run the *same* mutation against a different test to tell "the test does not cover this path" from "the mutation has no effect" (SP234, D-485).
- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the decisive step was proving reproducibility before writing any of them.** The two gates need `gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus `gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An independent Python probe first reproduced every committed value from fixed inputs: the TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. Mutating the PRF split or the exporter label each turned the corresponding gate red with `GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).
- **A byte-diff gate is only meaningful if the generator derives its output rather than echoing the committed file.** For `tls_legacy_vectors.h` / `sp5_tls_vectors.h` every field is derivable from fixed inputs, so a fresh generator can be proven correct by reproducing them exactly; the oracle-generated headers, by contrast, contain real handshake randomness and must only be structure-checked (the gate writes the regeneration next to the committed file and never diffs it). When a gate demands byte equality from a generator, first confirm the committed data is actually deterministic — if it embeds captured randomness the gate can never pass (SP233).
- **TLS 1.3 has no 48-byte master_secret: the oracle captures the exporter secret, whose length is the suite digest size.** `sp5_tls_oracle.h` stores `sp5_tls13_*_secret[32]` versus `sp5_tls12_*_secret[48]`, so a validator that hard-codes 48 rejects valid TLS 1.3 output. Length-check per version, not per field name (SP233).
- **Two TLS gates have a dead third phase: they reference Python generator scripts that do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and `scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, `gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, and in the four baked headers, and none of the 1181 backups contains them. Any gate that expects a file inside the build directory must be checked for *who produces it* (custom command / configure_file / copy); with no producer the branch is dead, and only an end-to-end run of the default path reveals it (SP232, D-481).
- **Six scripts still wrote their scratch into WSL `/tmp` after the earlier cleanup: `perf-floor-gate.sh`, `verify-s390x-gate.sh`, the three `scripts/ed25519/*.sh` probes and `scripts/gen-kats.py`.** All now use `$ROOT/.opencode/tmp` with an explicit `mkdir -p`; `perf-floor-gate.sh --selftest` still reports 56/56 and `bash -n` is clean, so the move cost nothing. The remaining `/tmp` mentions are comments and the intentional `/tmp/nowhere` negative-test strings in `qemu-cross-suite.sh` (SP232).
- **The `scripts/ed25519/*.sh` probes defaulted to `$ROOT/build`, which is a documents directory (ACCEPTANCE.md, AUDIT-*.md), not a CMake build tree** — so they failed at link time with `cannot find /mnt/f/AEAD/build/libaead.a`. The default is now `$ROOT/build-deliver`; `ct_negative_control.sh` then runs to EXIT=0 and its negative control genuinely detects the injected branch leak (`rounds flagged: 5/5`, FAILED). A default path is not validated by the directory existing — it is validated by the required artifact existing inside it (SP232, D-482).
- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support `mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with `mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`), which give the same "stdin is not at EOF yet" property without needing filesystem support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and remember `bash -n` cannot see filesystem-level failures — only an end-to-end run does (SP231, D-480).
- **The install-and-consume gate and its negative controls hold up end to end.** `install-consume.sh` passes (config + version files present, 42/42 public headers installed, downstream consumer builds and passes 2/2), and `install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the five historical install defects (missing aeadConfig.cmake, version mismatch, wrong exported target name, empty VERSION, missing headers) makes the gate fail, and restoring the tree makes it pass again. `thread-safety.sh` passes with `halt_on_error=1` (4/4, 1001 instrumentation points, no races) and `tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).
- **`scripts/check-tree-coverage.sh` turns "every configured tree has been executed" into a mutation-tested gate.** Four fixture trees cover NOTESTS (0 registered — a bench-only tree is not a gap), GAP (no log / 0 records), PARTIAL (fewer records than registered — a later partial ctest call replaced the full-run record) and OK, plus a mutation that empties a healthy log and must flip it to GAP. Real run: 29 test-bearing trees, 0 gaps, 16 partial (their full-suite evidence lives in `build/*.log`, not in LastTest.log) (SP230).
- **`set_source_files_properties(src PROPERTIES COMPILE_OPTIONS opt)` REPLACES the property; it does not append.** Using it to add `-Wno-sign-conversion` silently deleted `-mavx512f` from the RC2 translation units, surfacing as 35 `-Werror=psabi` / "target specific option mismatch" errors. The pre-existing SP4 suppression block had the same latent trap (harmless only because those files carry no per-file ISA options). Added `aead_append_file_option()` to read-then-append, used it in both places, and proved the ISA options still apply with `verify-isa-flags.sh` (SP229).
- **Assertions about an optimized object must be guarded by `__OPTIMIZE__`, or Debug builds stay red with failures that look like regressions.** `gcm_fused_spills` asserts 300..800 zmm instructions and <= 63 spills (the kernel measures 1369 / 912 at -O0); `bench_basis` asserts a whole-call ratio below 1.0 against OpenSSL, which cannot hold at -O0. After guarding both, the Debug trees are green (ssl3-debug 124/124, c0-debug 121/121) while Release keeps the assertions live — verified by mutating the ceiling to 1, which fails Release (rc=8) and passes Debug (SP229).
- **Nine gate scripts wrote their scratch directories and logs to WSL `/tmp`, violating the repo's hard "no system TEMP" rule.** Fixed to `"$ROOT/.opencode/tmp/..."` with `mkdir -p`, adding a `ROOT` definition where the script lacked one (tls1011-interop, tls1011-extra-interop, qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the old path inside an `echo` documentation string — a path relocation must sweep those too. All ten pass `bash -n` and the affected gates reproduce their prior verdicts; `check-missing` was mutation-checked by declaring an undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 after restore) (SP227, D-475).
- **A comment that contradicts the measured dispatch is a defect even when the behaviour is correct.** `src/core/aead_digest_internal.h` said MD5_AVX2's "single-stream entry point is a scalar fallback" and "Nothing selects this id today", while the auto dispatch log reads `MD5 -> md5-avx2` and `digest_auto_selection_liveness` asserts exactly that; `digest_api.c` documents the register-resident single-stream kernel. Corrected the comment to match measurement, behaviour untouched. When a kernel file exists, check the wiring and the tests before trusting any "nothing selects it" claim (SP226).
- **`ctest -R <name>` returns rc=0 when nothing matches, so it can fake a green mutation result.** The test-case name from `AEAD_TEST(x)` is not a ctest entry; the entry was `digest_dispatch`. A first mutation run therefore reported the mutant as surviving when nothing had run at all. Treat "No tests were found" as an error, and always report which ctest entry and which case produced the verdict (SP226, D-474).- **`aead_ctx_state` and `aead_ctx_kind_of` are both tested and called: `test_core_utils.c:402-409,458-467,487-488`, `test_modes.c:1610`, plus `aead.hpp` (7 sites) and `aead_key_sane`.** An earlier conclusion that `aead_ctx_state` was dead code was WRONG, caused by a malformed grep command. Before declaring any helper dead, re-run the search with a plain pattern and verify the exit status — a silent grep failure looks exactly like "no matches" (SP356 corrected, D-683).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **An interrupted mutation can leave the source mutated, and a backup taken by the script may capture the corrupted file.** A host abort left `src/x86/sha3_avx512.c` holding the mutant constant, and the backup written at the start of that run had the identical sha256 — restoring from it would have fossilised the bug, and a re-run would have treated the mutant as baseline. Recovered using the byte-identical Keccak round-constant table in `src/x86/sha3_bmi.c` as the independent authority, deleted the tainted backup, then re-ran for a clean red/green log. Check `sha256sum backup current` before believing any "restored" claim (SP225, D-473).
- **A malformed grep command reported "no matches" for `aead_ctx_state`, which was read as "dead code" and written into the record; a re-run with a plain pattern found 6 test call sites.** A silent grep failure (bad path, quoting, or `2>/dev/null`) is indistinguishable from "zero results". Before declaring any symbol unused, re-run the search, check the exit status, and grep the test directory explicitly (SP356 corrected, SP357, D-684).
- **All 53 `aead_hdr_valid` call sites check the return value and pass a kind matching the context variable; four "unchecked" hits from a regex scan were false positives (`||`-joined and multi-line conditions).** When auditing a guard function, confirm each hit in the source before reporting a missing check — a regex that misses `||` or line breaks reports checked calls as unchecked (SP358, D-685).
- **`aead_key_sane` triple-checks (NULL, header sanity, kind == KEY) and every key accessor returns a safe default on failure: cipher -> NONE, backend -> AUTO, rounds -> 0.** An accessor that reads a header field without validating the context type reports garbage for a foreign pointer; the safe default makes the failure observable instead (SP359, D-686).
- **`aead_status_str` covers all 20 `aead_status` values with a `default` "unknown status"; the test sweeps the enum and checks the strings carry no digits or minus signs.** A status-to-string table must be verified against the enum by parsing both and diffing, not by eye — a missing case silently returns the default for a real error code (SP360, D-687).














- **`aead_key_sane` is a triple check (NULL, hdr_sane, kind == KEY) and every key accessor returns a safe default on failure: cipher -> NONE, backend -> AUTO, rounds -> 0.** `aead_key_encrypt_block` checks both the SM4 and AES ops slots for NULL and falls back to the soft kernel with a SOFT note_use. A key accessor that reads a header field without the kind check reports garbage for a foreign pointer (SP375, D-702).
- **`aead_key_init_ex` validates six things (key_ctx, key, cipher domain, ChaCha20-exclusion, key_len, backend resolve) and zeroes the context before validating, so every failure path leaves it zeroed.** Key initialisation is where a partial schedule left in memory is a key material leak — zero first, validate second, and clear the H/L_*/L_$ temporaries at the end (SP376, D-703).
- **`aead_key_dbl` implements GF(2^128) doubling exactly per SP 8000-38B (msb from in[0]>>7, mask=0u-msb, left-shift with carry, conditional 0x87) and passes 4 independent reference vectors.** When verifying a field-multiplication primitive, write the reference in a second language and test edge inputs (all-zero, MSB-only, all-ones, single bit) — a wrong reduction constant or a missing carry is invisible in normal use (SP377, D-704).
- **`aead_aes_expand_key_auto` switches over all five x86 backends but gates the GFNI schedule on `aead_backend_available(GFNI)`; `aead_sm4_expand_key_auto` gates the RISC-V ZKSED schedule on `AEAD_RV_ZKSED`; both fall back to the portable schedule.** A key schedule dispatcher must gate on the instruction the kernel executes, not on the backend id, and must have a portable fallback — otherwise a backend without an accelerated schedule produces a wrong key (SP378, D-705).
- **`aead_hdr_init` writes all 10 header fields explicitly (magic = BASE^kind, abi, kind, state=READY, flags, cipher, backend, rounds, key_len, reserved=0) and `aead_hdr_valid` checks NULL, magic, abi and kind.** A header initializer that omits a field leaves it with whatever the context buffer held — explicit writes for every field, including `reserved`, are what make a new field safe to add (SP379, D-706).
- **All 19 `aead_hdr_init` call sites pass a kind matching the context type they initialise (CCM/CCP/EAX/GCM/OCB/SIV/KEY/CHACHA20/POLY1305/CMAC/GHASH/POLYVAL/STREAM/XTS/SHA256/HMAC/HKDF).** The magic is BASE^kind, so a wrong kind at one call site makes every later `hdr_valid` reject the context — verify the kind at each site, not just the header layout (SP380, D-707).
- **`aead_key_encrypt_block` calls the ops slots with the exact typedef arity (SM4: out/in/rk = 3; AES: out/in/rk/rounds = 4) and the soft fallbacks match; `aead_secure_zero` appears 914 times across 20+ source files.** Ops-slot calls are compile-checked, but the arity check is worth recording because a silent signature drift (adding a parameter to the typedef without updating the call) is caught only by the compiler — and only if the call goes through the typed pointer (SP381, D-708).
- **Every key-material path in `aead_key.c` is zeroised (`key_fail` on error, `key_init_ex` before validation and for the H/L_* temporaries) and 35 clear/cleanup functions across src/ carry `aead_secure_zero`.** There is no `aead_key_decrypt_block` — every eager constant starts from E(K, 0^128), so only the encrypt direction is needed. When auditing zeroisation, list the functions that *do* hold key material and confirm each zeroes, rather than counting call sites (SP382, D-709).
- **All 18 non-FREE ctx kinds have a matching clear function (KEY, SIV_KEY, STREAM, XTS, CMAC, GHASH, POLYVAL, CHACHA20, POLY1305, SHA256, HMAC_SHA256, HKDF_SHA256, GCM/CCM/EAX/OCB/CCP_STREAM, ANY_STREAM), 46 clear functions in total.** When auditing key-material hygiene, map every context kind to its clear path by name convention and confirm existence — a context type with no clear function leaves key material resident after use (SP383, D-710).
- **`aead_secure_zero` uses three paths (128-bit or 64-bit bulk plus a byte tail) and a 630-case simulation confirms it writes exactly `len` bytes for every length/alignment combination, with all writes volatile.** A zeroise loop that over- or under-writes leaves key material resident or corrupts adjacent memory — verify by simulating the head/bulk/tail arithmetic across lengths and alignments, not by reading the loop (SP384, D-711).
- **`aead_ct_memcmp` runs an unconditional `len`-iteration loop with `diff |= pa[i]^pb[i]` and returns `1u - ct_is_zero(diff)` (0 = equal); the `diff==0` boundary is correct in a 7-vector model.** A constant-time compare must not break early and must map the zero accumulator to "equal" — model the accumulator-to-return conversion at the boundary, because `1 - is_zero(0)` is the one input where the polarity flips (SP385, D-712).
- **`aead_ct_is_zero_u32(v) = (v-1u)>>31 & 1` is correct only for v in 0..0xFF, and both call sites (ct_memcmp's `diff`, pkcs7's `diff`) pass byte-derived values in that domain.** A `(v-1)>>31` zero test looks like it works for any uint32, but for v >= 2^31 it returns 1 for v==0-like inputs — before trusting it, scan the full domain and confirm every caller's accumulator is built from byte operations (SP386, D-713).
- **For `len < 16`, `aead_pkcs7_unpad` zero-fills a 16-byte block, validates it as a whole block, then rejects when `pad > len` — this keeps the pad check branch-free with respect to padding contents.** A short-buffer pad check must not early-reject on length alone; validate the implied whole block, then bound the claimed pad by the actual length (SP388, D-715).
- **`aead_partial_overlap(p, len, q, len2)` returns 0 for NULL/zero-length and for exact equality (legal in-place), and uses `(q-p) < len` when `p < q` else `(p-q) < len2` — adjacent ranges (distance == len) do not overlap.** When checking partial overlap, treat exact equality as legal in-place and use a half-open interval model so touching ranges are not misreported as overlapping (SP389, D-716).
- **`aead_wipe128_t` is defined only when `__SIZEOF_INT128__ == 16` and used for 16-byte aligned volatile stores; the `#else` path uses `uint64_t`, and both paths keep byte loops for the unaligned head and tail.** A wide-store wipe must gate the type on availability and preserve exact byte coverage at the boundaries (SP393, D-720).
- **`aead_ranges_overlap` treats exact pointer equality as overlap (used where in-place is forbidden, always guarded by `in != out`), while `aead_partial_overlap` treats it as legal in-place.** When two overlap helpers coexist, pin the exact-equality case explicitly and verify by exhaustive enumeration that the only difference is that case (SP398, D-725).
- **`block_key_get` rejects a cipher/want_sm4 mismatch with `AEAD_ERR_STATE` and validates AES rounds ∈ {10,12,14} with `AEAD_ERR_CTX_CORRUPT`; poison backends fail the dispatch path with `AEAD_ERR_INTERNAL`.** A boolean selector must be checked against the context's actual cipher, not trusted — model both directions of the mismatch (SM4 key+AES request, AES key+SM4 request) and the rounds domain (SP399, D-726).
- **`aead_poison_check` is dead code: `src/` has 0 call sites and `tests/` has 0 references; it is an `AEAD_INLINE` internal helper (same family as SP345 `aead_ct_eq_u8`).** When an internal inline helper has no caller, record it as dead code and defer the delete/keep decision to the user — do not silently remove an internal header symbol that a future caller may need (SP404, D-731).
- **`aead_key_init_ex` zeroises the context *before* validating, so every failure path leaves a fully zeroed context; it rejects `cipher >= COUNT`, `NONE`, and `CHACHA20` (no schedule) with `AEAD_ERR_INVALID_ARG`, then key_len and backend.** Validate after zeroing, not before — that is what guarantees the failure-path invariant cheaply (SP408, D-735).
- **`aead_key_fail` zeroes the whole key context (schedule included) on the encrypt-block failure path; the `h = E(K,0)` temporary is a derived per-key constant, not raw key material, and that failure path is unreachable because the poison backend is rejected earlier at `backend_resolve`.** When auditing a failure path, distinguish raw key material (must wipe) from derived constants (may stay), and check reachability — an unreachable failure path is a defence-in-depth gap, not a leak (SP410, D-737).
- **`aead_key_dbl` duplicates `aead_dbl_128` (GF(2^128) doubling, semantically equivalent in an 8-vector model) even though `aead_key.c` already includes `aead_api_internal.h` and that header explicitly warns against copying the helper.** When two helpers implement the same mathematical operation, unify them — a byte-loop copy and a 64-bit copy will drift on byte order, in-place safety, or reduction constant (SP411, D-738).
- **`aead_backend_announce` has no side effect in a shipped build (`AEAD_BACKEND_REPORT` expands to `((void)0)`), and `aead_cpu_init` uses a CAS(UNINIT->BUSY) single-initialiser with a bounded yield wait loop for the other threads.** A report hook must be inert in release builds (otherwise `-Werror` on the unused parameter), and a one-time init must gate every shared store behind the READY state (SP420, D-747).
- **`aead_init` uses a 4-state machine (UNINIT=0/BUSY=1/OK=2/FAIL=3) with CAS(UNINIT->BUSY) as the single initialiser gate; a selftest that returns NOT_SUPPORTED falls back to SOFT rather than failing.** A library init state machine must publish the failure as a distinct terminal state (not silently retry), and a missing KAT table is not a library failure when SOFT always exists (SP423, D-750).
- **`aead_name_eq` folds A-Z to a-z per character and requires both strings to end together (length equality), so `aes` does not match `aesni`.** A name comparator must be case-insensitive *and* length-exact — a prefix match would let a short alias silently shadow a longer backend name in the parse table (SP425, D-752).
- **`aead_backend_ops` has 22 fields (not 24 — SP394 misrecorded) and `AEAD_SOFT_OPS_INIT` lists exactly 22 slots (11 non-NULL + 11 NULL).** When auditing an ops-table initializer, count the struct fields directly and compare against the initializer slot count — a positional initializer with a mismatched count is a silent corruption of every later slot (SP428, D-755).
- **`aead_neon_counted_ops` has exactly 22 slots matching `aead_neon_ops` slot-for-slot in NULL pattern (0 mismatches after stripping comments).** When comparing a counted wrapper table against its base table, strip comments first — a block comment inside an initializer inflates the naive slot count (SP429, D-756).
- **`aead_soft_selftest` carries the AES-128 FIPS-197 Appendix C.1 vector (key 000102..0f, ct 69c4e0d8..c55a) both directions and the SHA-256("abc") digest, zeroing `rk`/`dig` on every path.** When auditing a selftest, verify the vectors against an independent implementation (hashlib/pycryptodome), not just against the code — and confirm every exit path wipes the key schedule (SP430, D-757).
