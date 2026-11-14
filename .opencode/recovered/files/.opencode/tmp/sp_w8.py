#!/usr/bin/env python3
import io

# plan.md: 追加 SP237 五项清理记录到剩余工作
p = '/mnt/f/AEAD/.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''

## SP237（2026-11-08）：五项代码清理（用户决策 1-c/2-a/3-a/4-b/5-b）
| 项 | 决策 | 符号 | 处置 | 证据 |
|---|---|---|---|---|
| D-492 | (c) 接受偶发并标注为已知噪声 | `tests/modes/test_constant_time.c` | discover.md D-492 改"已闭环"；不改阈值、不加重试 | `.opencode/discover.md:1506` |
| SP345 | (a) 删除 | `aead_ct_eq_u8`（`src/core/aead_internal.h:348`） | 零调用方，已移除 | `grep aead_ct_eq_u8 src/` 0 命中 |
| SP404 | (a) 删除 | `aead_poison_check`（`src/core/aead_api_internal.h:74`） | 零调用方，已移除 | `grep aead_poison_check src/` 0 命中 |
| SP411 | (b) 统一 | `aead_key_dbl` → `aead_dbl_128` | `src/core/aead_key.c:170-171` 改用公共实现，静态副本已移除 | `grep aead_key_dbl src/` 0 命中 |
| SP449 | (b) 统一语义 | `aead_ranges_overlap` | a==b → 0，与 `aead_partial_overlap`（`src/aead/aead_common.c:36`）一致；`tests/soft/test_core_utils.c:290` 已改 | `src/core/aead_core.c:204-206` |

C0：build-deliver 0 error 0 warning；ctest 124/124；变异测试 4/4 红→绿（dbl-mask、dbl-shift、dbl-decl、overlap-eq）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# process.md: 追加 SP237 里程碑
p2 = '/mnt/f/AEAD/.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block2 = '''
## SP237（2026-11-08）：五项代码清理（SP345-a/SP404-a/SP411-b/SP449-b/D-492-c）
- SP345：`aead_ct_eq_u8`（`src/core/aead_internal.h:348`）零调用方，已删除（SP345-a）。
- SP404：`aead_poison_check`（`src/core/aead_api_internal.h:74`）零调用方，已删除（SP404-a）。
- SP411：`aead_key_dbl`（`src/core/aead_key.c:37`）→ `aead_dbl_128`（`src/aead/aead_common.c:73`），调用方 `:170-171` 已改，静态副本已移除（SP411-b）。
- SP449：`aead_ranges_overlap`（`src/core/aead_core.c:193`）a==b → 0，与 `aead_partial_overlap`（`src/aead/aead_common.c:36`）语义一致；`tests/soft/test_core_utils.c:290` 已改（SP449-b）。
- D-492：`test_constant_time` 矩阵内偶发 FAIL 判定为已知计时噪声，已标注，不改阈值、不加重试（D-492-c）。
- C0：build-deliver 0 error 0 warning，ctest 124/124，变异测试 4/4 红→绿。
- 四文件：plan.md +4 行表，process.md 本段，discover.md D-492 已闭环，memory.md 无新增（原则已充分）。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block2
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

# discover.md: SP236/D-492 已在手工编辑处闭环；此处追加一条收口索引
p3 = '/mnt/f/AEAD/.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''

## D-500（收口索引）SP237 五项清理
[排查] 用户 2026-11-08 决策：D-492 (c)、SP345 (a)、SP404 (a)、SP411 (b)、SP449 (b)。
[结论] 全部执行完毕；C0 0/0/0，ctest 124/124，变异 4/4 红→绿；无余留待决。
[证据] plan.md 表行；process.md SP237 段；src/ 四文件编辑（见上）；tests/soft/test_core_utils.c:290。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

