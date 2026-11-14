#!/usr/bin/env python3
import io

p2 = '/mnt/f/AEAD/.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block2 = '''
## SP238（2026-11-08）：P9 最终验收收口
- plan.md P9 阶段 `[~]` → `[x]`：四配置 C0 全绿（94/97/96/96，串行），七平台交叉 0/0，六套互操作矩阵全绿（24+16+13+20+8+21+6）。
- `build/DELIVERY.md` §7 缺口全部诚实处置（不宣称全部达标）：
  - #34 RISC-V/LoongArch GHASH 归属 —— D-142 已闭环（`build/D142-CLOSURE.md`）：手写 `sp9_*` wrapper 只加 arch-local `SP4_NOTE_FAST` 从不调 `aead_backend_note_use()`，公共计数器恒 0；加速表里放 portable 函数既谎报能力又不记账。修法：`SP4_NOTE_BE`/`SP4_NOTE_SOFT` 按实际路径记账、无内核槽位改 NULL、四处 portable 回退补 SOFT、新增 `aead_backend_provides_ghash()`、计数守恒。红证 M9/M10，还原后全绿。七平台交叉 ctest 全绿（riscv/loong/mips 83/83，原各 2 红）。
  - #35 RISC-V 无性能数字 —— 环境限制，非代码缺陷：本机无 RISC-V 真机，qemu-user 不建模流水线，墙钟不可测。已标注并留有 `build/RISCV-KERNEL-PERF.md` 指令数证据（2026-10-30：soft 6354 vs Zknh 3110 每块，2.04x，确定性可复演）。无可动手项。
- `tests/modes/test_constant_time.c`（64 KiB，25 条例）全绿；SP237 五项清理（D-492(c)/SP345(a)/SP404(a)/SP411(b)/SP449(b)）已并入。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block2
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '/mnt/f/AEAD/.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''

## D-501（收口索引）P9 最终验收 + SP237 并入
[排查] plan.md P9 `[~]` → `[x]`，`build/DELIVERY.md` §7 #34/#35 诚实处置。
[结论] P9 闭环：四配置 C0 全绿，七平台交叉 0/0，六套互操作全绿；#34 已闭环（D-142），#35 环境限制（已标注，无代码缺陷）。
[证据] plan.md:109；process.md SP238 段；`build/D142-CLOSURE.md`；`build/RISCV-KERNEL-PERF.md`；DELIVERY.md §7。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

