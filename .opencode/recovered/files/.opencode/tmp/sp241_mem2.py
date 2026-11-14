import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-496 文档里的环境声明会静默失配，且路径存在性不等于可用
[症状] `docs/build/VERIFICATION_BUILD.md` §0 声称 MSVC 19.51.36257，位于
     `…\\Visual Studio\\18\\BuildTools\\…\\vcvars64.bat`；实测 cl.exe 为
     **19.44.35229**（toolset 14.44.35207），且该路径**不存在**。
[根因] 环境声明是一次性抄录的快照，没有任何机制在工具链变化后更新它；
     而"路径存在"也不是可用性的判据——真实路径随安装版本/版本通道而变。
[判据] ① 文档中凡声称具体版本/绝对路径的，必须由脚本**发现**而非硬编码
     （`build-msvc.ps1` 先 `vswhere` 再按 Enterprise/Professional/Community/
     BuildTools 回退就是正确写法）；② 审计文档环境块时逐条与
     `uname`/`--version`/`command -v` 实测比对，`MATCH`/`DIFFERS` 列表化；
     ③ 版本号与路径要分开核对：版本对而路径错（或反之）都是缺陷。
[实测] 6 项环境声明与 8 项 CPU 特性全部 MATCH；MSVC 版本与路径均 DIFFERS。
[同族] D-482（默认路径指向文档目录）、D-486（引用不存在的产物目录）。

## D-497 基准不命名它测量的后端，结论会静默漂移（§9 性能表整体失真）
[症状] `docs/performance.md` §9 声称 Phase 10 遗留算法比 OpenSSL **慢 1.6–15.8x**；
     同一台机器、同一脚本、公平口径（两侧上下文均在计时区外）实测为
     **0.05–0.10x（更快）**，8 KiB/64 KiB 一致、OpenSSL 两条查找路径一致。
[根因] ① **基准不命名后端**：`bench_phase10.c` 与 `bench_ratio.sh` 都调用公开
     `*_encrypt_blocks`、都不设 `AEAD_FORCE_BACKEND`，结果静默跟随库当时选择
     的后端——旧库这些算法只有软实现，现在分发到 GFNI/比特切片内核；
     ② 旧 harness 的 `ossl_ecb()` 在**计时区内**新建 OpenSSL 上下文，而本库侧
     复用预建密钥调度，两侧操作不对称。
[判据] ① 任何性能表必须**显式写出它测量的后端**（如 "Ours (auto, gfni)"），
     否则跨版本不可比；② 复现命令必须能一键切换口径
     （`AEAD_FORCE_BACKEND=soft|gfni`）；③ 比较两侧必须计时**同一种操作**
     （密钥调度/上下文构建应在两侧都移到计时区外）；④ 用旧 `libaead.a`
     重跑同一探针是判定"表是否过期"的最短路径——本例 2026-10-23 的库复现了
     旧表（3.55x/5.73x/12.27x slower），直接证明旧表测的是被取代的库。
[实测] `AEAD_FORCE_BACKEND=soft` → Camellia 19.9–21.2 / ARIA 68.4–68.6 /
     3DES 138–143 cpb（与旧表同量级同排序）；`auto` → gfni 1.01/0.61 cpb；
     公平探针 → 0.10x/0.05x/0.08x，全部 byte-exact。
[同族] D-485（阈值以下未执行）、D-487（死代码变异）、D-458（地板来源文本）。

## D-498 复现脚本链接不存在的库，且失败被陈旧二进制掩盖
[症状] `docs/performance.md` §9.3 的复现命令链接 `.opencode/tmp/b-full/libaead.a`
     ——该文件**从未被任何脚本创建**，命令在链接期即失败（D-481 家族）。
     补上 fail-closed 守卫后，删掉守卫的变异**仍 exit 0**：因为 `$OUT/p` 里
     上一次运行留下的二进制被静默执行，编译失败被掩盖。
[根因] ① 文档引用了没有生产者的路径；② 构建脚本未在编译前清理产物，
     失败路径因此退化为"跑旧二进制"。
[判据] ① 复现脚本引用的每个路径都要可追溯到生产者；② 编译前必须
     `rm -f` 目标二进制，否则"编译失败"与"跑旧结果"不可区分；
     ③ 缺库必须 fail-closed 并打印可执行的下一步（该跑哪条命令）。
[实测] 指向目录（编译必失败）时：陈旧二进制未执行、rc=1；
     删守卫变异 rc=1 + `BUILD_FAIL`；还原 sha256 逐字节一致。
[同族] D-481（引用不存在的生成器）、D-317（旧二进制静默运行）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A performance table that does not name the backend it measured silently tracks "
    "whatever the library latched, and becomes wrong the day the dispatcher changes.** "
    "`docs/performance.md` section 9 claimed the Phase 10 legacy ciphers were 1.6-15.8x "
    "*slower* than OpenSSL; a fair probe (both sides build their context outside the timed "
    "region) measures **0.05-0.10x, i.e. faster**, byte-exact, at 8 KiB and 64 KiB. "
    "`AEAD_FORCE_BACKEND=soft` reproduces the old ordering (Camellia 19.9-21.2, ARIA "
    "68.4-68.6, 3DES 138-143 cpb) while `auto` latches gfni (1.01/0.61), and re-running the "
    "same probe against the 2026-10-23 `libaead.a` reproduces the old table exactly "
    "(3.55x/5.73x/12.27x slower) — proof the table measured a superseded library. Neither "
    "benchmark harness sets `AEAD_FORCE_BACKEND`, and the old one built a fresh OpenSSL "
    "context *inside* the timed region while our side reused a pre-built schedule. Rules: "
    "state the backend in the table heading, make the reproduce command switchable "
    "(`AEAD_FORCE_BACKEND=soft|gfni`), time the same operation on both sides, and use an "
    "old `libaead.a` to decide whether a table has expired (SP241, D-497).\n"
    "- **A documented environment claim is a snapshot that nothing updates, and 'the path "
    "exists' is not 'the toolchain is the one documented'.** `VERIFICATION_BUILD.md` named "
    "MSVC 19.51.36257 at `...\\18\\BuildTools\\...\\vcvars64.bat`; the real `cl.exe` is "
    "19.44.35229 under `2022\\Enterprise`, and that path does not exist. Have scripts "
    "*discover* the toolchain (`vswhere` first, then Enterprise/Professional/Community/"
    "BuildTools fallbacks) instead of hard-coding it, and when auditing an environment block "
    "compare every line against live `uname`/`--version`/`command -v` output, version and "
    "path separately (SP241, D-496).\n"
    "- **A reproduce script that does not delete its previous binary turns a compile failure "
    "into 'it ran the old library'.** `bench_ratio.sh` linked `.opencode/tmp/b-full/libaead.a` "
    "— a file no script ever creates — so the documented command died at link time. After "
    "adding a fail-closed missing-library guard, a mutant that deleted the guard still "
    "exited 0: the stale `$OUT/p` from the previous run was executed instead. `rm -f \"$OUT/p\"` "
    "before compiling makes the failure path distinguishable; verify by pointing the library "
    "at a directory (compile must fail) and asserting the stale binary did not run (SP241, D-498).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

