import io

p = '.opencode/process.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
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
环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行 124 项中 9 项 `SIGHUP`
（与 D-464 同型），单独重跑取证中。
报告 `build/SP229-DEBUG-BUILD-FIXES.md`，D-477。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('process.md updated')

