import io

PLAN = '- SP229：Debug 构建长期红色（三处缺陷）——① `build-ssl3-debug` 重建即失败：`rc2_body.inc:194-195` 的 `-Wsign-conversion` 实为 **GCC 13 自带 `<avx512fintrin.h>` 伪告警**（`__mmask16 __mask = 0xFFFF`），最小复现证明 -O0 warn、-O1/O2/O3 clean；修法是仅对两个含 rc2_body.inc 的 TU 在 **Debug** 构建追加 `-Wno-sign-conversion`。② 顺带发现 `set_source_files_properties(COMPILE_OPTIONS)` 是**替换**而非追加——第一版修复把 `-mavx512f` 抹掉并爆出 35 条 psabi/mismatch 错误，且既有 SP4 抑制块有同样潜伏陷阱；新增 `aead_append_file_option()` 供两处共用，`verify-isa-flags.sh` 重跑 PASS。③ Debug 即使编过也红：`gcm_fused_spills` 断言优化后对象的 300..800 条 zmm 指令与 ≤63 spill（-O0 实测 1369/912），`bench_basis` 断言 `ratio<1.0`；两处加 `#if defined(__OPTIMIZE__)` 守卫。验证：ssl3-debug 124/124、c0-debug 121/121、deliver 124/124、wsl-release-native 124/124，7 棵 SP4 交叉树 0/0。变异（ceiling 63→1）：Release FAIL rc=8（断言有牙齿）、Debug PASS（守卫生效），恢复后双绿。build/SP229-DEBUG-BUILD-FIXES.md，D-477。\n'

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
if not s.endswith('\n'):
    s += '\n'
s += PLAN
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md: SP229 line appended')

