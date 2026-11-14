import io, os

ROOT = '/mnt/f/AEAD'

# ---- memory.md: replace the false-positive bullet ----
p = os.path.join(ROOT, '.opencode', 'memory.md')
s = io.open(p, encoding='utf-8', newline='').read()

old = """- **A documented environment claim is a snapshot that nothing updates, and 'the path 
exists' is not 'the toolchain is the one documented'.** `VERIFICATION_BUILD.md` named 
MSVC 19.51.36257 at `...\\18\\BuildTools\\...\\vcvars64.bat`; the real `cl.exe` is 
19.44.35229 under `2022\\Enterprise`, and that path does not exist. Have scripts 
"*discover* the toolchain (`vswhere` first, then Enterprise/Professional/Community/
BuildTools fallbacks) instead of hard-coding it, and when auditing an environment block 
compare every line against live `uname`/`--version`/`command -v` output, version and 
path separately (SP241, D-496)."""

if old not in s:
    # try with the exact text actually written
    i = s.find('**A documented environment claim is a snapshot')
    print('bullet not found verbatim; showing actual:')
    print(repr(s[i:i+700]))
else:
    new = """- **When auditing a documented toolchain, reproduce the script's own selection logic — `command -v <tool>` compares against the wrong install.** I reported `VERIFICATION_BUILD.md`'s MSVC claim as stale (19.51.36257 at `...\\18\\BuildTools\\...`) after reading the version from the `cl.exe` on `PATH`, which was 19.44.35229 from `2022\\Enterprise`. Both installs exist on this machine; `vswhere -latest` selects `18\\BuildTools`, whose cl.exe **is** 19.51.36257, and the documented vcvars path exists. The doc was correct and my edit was reverted. Rule: if a script locates its toolchain via `vswhere`/a candidate list, audit the claim by running that same selection, not by resolving the tool name; and before reporting a mismatch, confirm both sides are the same install (SP241, D-496)."""
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('memory bullet corrected')

# ---- plan.md: correct the SP241 line ----
p2 = os.path.join(ROOT, '.opencode', 'plan.md')
s2 = io.open(p2, encoding='utf-8', newline='').read()
i = s2.find('- SP241：')
j = s2.find('\n', i)
old_line = s2[i:j]
new_line = ('- SP241：`docs/` 可执行性审计——① 环境声明**全部正确**（含 MSVC 19.51.36257 @ '
            '`18\\BuildTools`；我一度用 `command -v cl.exe` 误判失配并改文档，实为 2022\\Enterprise '
            '工具集张冠李戴，**已回退**，D-496 记为误报）；② 文档 8 条 `wsl …` 调用、6 个脚本、'
            '全部标志、8 个 `PERF_FLOOR_*` 常量（0 差异）、25 条日志索引（18 实体全在、7 通配符生产者'
            '经实跑确认）全部有效；③ **§9 性能表整体失真（重大）**：文档声称 Phase 10 算法比 OpenSSL '
            '慢 1.6–15.8x，公平实测（上下文均在计时区外）为 **0.05–0.10x（更快）**，8 KiB/64 KiB 一致、'
            'fetch/legacy 两条 OpenSSL 路径一致；`AEAD_FORCE_BACKEND=soft` 复现旧口径'
            '（Camellia 19.9–21.2 / ARIA 68.4–68.6 / 3DES 138–143 cpb），`auto` latches gfni（1.01/0.61）；'
            '根因是**基准不命名它测量的后端**（两个 harness 均 0 处设置 `AEAD_FORCE_BACKEND`），'
            '用 2026-10-23 的 libaead.a 重跑同一探针复现旧表（3.55x/5.73x/12.27x slower）；'
            '旧 `bench_phase10.c` 还在计时区内新建 OpenSSL 上下文（两侧操作不对称）；'
            '文档 §9 已重写（新表 + 旧表标注 superseded + §9.1/9.2/9.3 同步）。'
            '④ 顺带修 `bench_ratio.sh` 死引用（`.opencode/tmp/b-full/libaead.a` 从未被任何脚本创建）'
            '并补陈旧二进制清理。变异：soft 口径使 Camellia 1.13→19.37 cpb（行为改变）、'
            '删陈旧二进制清理 → rc=1 且陈旧二进制未执行、删缺库守卫 → rc=1，还原 sha256 逐字节一致。'
            'build/SP241-DOCS-EXECUTABILITY-AUDIT.md。')
s2 = s2.replace(old_line, new_line, 1)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('plan.md SP241 line corrected')

# ---- process.md ----
p3 = os.path.join(ROOT, '.opencode', 'process.md')
s3 = io.open(p3, encoding='utf-8', newline='').read()
i3 = s3.find('## SP241 —')
j3 = s3.find('\n## ', i3 + 5)
old_block = s3[i3:j3]
new_block = """## SP241 — docs/ 可执行性审计：§9 性能表整体失真（+ 一次已纠正的误报）
**① 环境声明全部正确**：`VERIFICATION_BUILD.md` §0 的 MSVC 19.51.36257 @
`18\\BuildTools`、6 项环境声明、8 项 CPU 特性全部 MATCH。我一度用
`command -v cl.exe`（PATH 上是 2022\\Enterprise 的 19.44.35229）误判失配并改了文档，
**实为误报，已全部回退**（D-496 记为取证口径错误）。
**② 文档命令/标志/常量**：8 条 `wsl …` 调用引用的 6 个脚本全在、标志全被接受；
8 个 `PERF_FLOOR_*` 与 `floor_for()` 逐值一致（0 差异）且 `ALL_PRIMITIVES` 全覆盖；
25 条日志索引 18 实体全在、7 通配符生产者经实跑确认。
**③ §9 性能表整体失真（重大）**：公平探针（两侧上下文均在计时区外）实测
**0.05–0.10x（更快）**：3DES 4.92/58.3、Camellia 0.83/8.35、ARIA 0.50/10.34 cpb，
8 KiB 与 64 KiB 一致，`EVP_CIPHER_fetch` 与 `EVP_get_cipherbyname` 同实现。
`AEAD_FORCE_BACKEND=soft` 复现旧口径（Camellia 19.9–21.2、ARIA 68.4–68.6、
3DES 138–143、SM3 11.4 cpb ⇒ 2.3x/6.4x/2.3x/2.3x slower），`auto` latches gfni
（1.01/0.61）。根因：**基准不命名它测量的后端**（两个 harness 各 0 处设置
`AEAD_FORCE_BACKEND`），结果静默跟随库当时的选择；用 2026-10-23 的 libaead.a
重跑同一探针复现旧表（3.55x/5.73x/12.27x slower）。旧 `bench_phase10.c` 另有
缺陷：`ossl_ecb()` 在计时区内新建 OpenSSL 上下文（本库侧复用预建调度）。
文档 §9 已重写：新表（auto/gfni）、旧表标注 superseded、§9.1 列各原语内核
（Camellia/ARIA/SEED→gfni、3DES→des_bitsliced_avx2、SM3/IDEA/Ascon→软核）、
§9.2 R12 结论改为已达标、§9.3 补两种后端复现命令。
**④ 顺带修复**：`bench_ratio.sh` 链接 `.opencode/tmp/b-full/libaead.a`
（从未被任何脚本创建）⇒ 链接期失败；改为 `build/wsl-release-native/libaead.a`
（可 `AEAD_RATIO_LIB` 覆盖）+ fail-closed 守卫 + 陈旧二进制清理。
**变异**：soft 口径使 Camellia 1.13→19.37 cpb（比值 0.10x→2.33x）；
删陈旧二进制清理 → rc=1 且陈旧二进制未执行；删缺库守卫 → rc=1 + BUILD_FAIL；
还原 sha256 逐字节一致。
报告 `build/SP241-DOCS-EXECUTABILITY-AUDIT.md`。"""
s3 = s3.replace(old_block, new_block, 1)
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('process.md SP241 block corrected')

