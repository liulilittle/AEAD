import io

# ---------- plan.md ----------
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP241：`docs/` 可执行性审计——① `VERIFICATION_BUILD.md` 的 MSVC 声明失配'
        '（声称 19.51.36257 与不存在的 `…\18\BuildTools\…vcvars64.bat`；实测 cl.exe '
        '**19.44.35229** / `…\2022\Enterprise\…`），改为描述 `build-msvc.ps1` 的 vswhere+回退真实行为；'
        '② 文档 8 条 `wsl …` 调用、6 个脚本、全部标志、8 个 `PERF_FLOOR_*` 常量（0 差异）、'
        '25 条日志索引（18 实体全在、7 通配符生产者经实跑确认）全部有效；'
        '③ **§9 性能表整体失真（重大）**：文档声称 Phase 10 算法比 OpenSSL 慢 1.6–15.8x，'
        '公平实测（上下文均在计时区外）为 **0.05–0.10x（更快）**，8 KiB/64 KiB 一致、'
        'fetch/legacy 两条 OpenSSL 路径一致；`AEAD_FORCE_BACKEND=soft` 复现旧口径'
        '（Camellia 19.9–21.2 / ARIA 68.4–68.6 / 3DES 138–143 cpb），`auto` latches gfni（1.01/0.61）；'
        '根因是**基准不命名它测量的后端**（两个 harness 均 0 处设置 `AEAD_FORCE_BACKEND`），'
        '用 2026-10-23 的 libaead.a 重跑同一探针复现旧表（3.55x/5.73x/12.27x slower）；'
        '旧 `bench_phase10.c` 还在计时区内新建 OpenSSL 上下文（两侧操作不对称）；'
        '文档 §9 已重写（新表 + 旧表标注 superseded + §9.1/9.2/9.3 同步）。'
        '④ 顺带修 `bench_ratio.sh` 死引用（`.opencode/tmp/b-full/libaead.a` 从未被任何脚本创建）。'
        '变异：soft 口径使 Camellia 1.13→19.37 cpb（行为改变）、删陈旧二进制清理 → rc=1 且陈旧二进制未执行、'
        '删缺库守卫 → rc=1，还原 sha256 逐字节一致。build/SP241-DOCS-EXECUTABILITY-AUDIT.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# ---------- process.md ----------
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP241 — docs/ 可执行性审计：MSVC 失配 + §9 性能表整体失真
**① 环境声明**：`VERIFICATION_BUILD.md` §0 的 MSVC 版本（19.51.36257）与
vcvars 路径（`…\\18\\BuildTools\\…`，不存在）均失配；实测 cl.exe **19.44.35229**、
实际路径 `…\\2022\\Enterprise\\…`。其余 6 项环境声明与 8 项 CPU 特性全部 MATCH。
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
报告 `build/SP241-DOCS-EXECUTABILITY-AUDIT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

