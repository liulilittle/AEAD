import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP265：孤儿宏报告——**只存在于自身头文件的公共宏**（文档/src/tests/bench '
    '全无）：初版 12 个 = SP260 白名单 10 个 + **2 个新发现**。'
    '**真实发现**：`AEAD_ROUND16/64` 是函数式宏（向上取整），位于 '
    '`aead_common.h` "Expanded key material sizes" 小节（**位置不当**），'
    '**全仓库零使用**（取整均内联计算）→ **删除**。'
    '**C0**：build-deliver 零错误、ctest **124/124**（`perf_floor_headroom` '
    '首次红是陈旧测量记录，重跑 `perf-floor-gate.sh` 后 PASS，非回归）。'
    '新增门禁 `scripts/check-doc-orphans.py`（扫 src/tests/docs/bench，'
    '排除 guard 与 KNOWN 白名单）：**PASS**。'
    '**门禁互扫陷阱（D-536 复发）**：新门禁 KNOWN 表引用 SP260 白名单宏名 → '
    'SP260 门禁报"10 个全部已被使用"；修法=`all_text()` 双向排除对方。'
    '**变异 5/5 KILLED**（A 禁 src、B 禁 docs、C 禁 tests、D 忽略 KNOWN、'
    'E 禁 guard 排除）。build/SP265-ORPHAN-MACROS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP265 — 孤儿宏报告：只存在于自身头文件的公共宏
**清点**：头文件公共宏 355 个（排除 guard）；**只在自身头文件出现** 12 个
= SP260 白名单 10 个 + **2 个新发现**。
**真实发现**：`AEAD_ROUND16(n)`/`AEAD_ROUND64(n)` 是函数式宏（向上取整），
位于 `aead_common.h` 的 "Expanded key material sizes" 小节（**位置不当**），
**全仓库零使用**（`src/`、`tests/`、`bench/`、`docs/` 全无；取整均内联计算）
→ **删除**（`aead_common.h:123-124`）。
**C0**：build-deliver 零错误；ctest **124/124 通过**
（`perf_floor_headroom` 首次红是**陈旧测量记录**——`bench_digest` 重建后
hash 变化，重跑 `perf-floor-gate.sh` 后 PASS，非回归）。
**新门禁** `scripts/check-doc-orphans.py`：扫 `src/`、`tests/`、`docs/`、
`bench/`（**不含 scripts/**——门禁清单不算使用），排除 guard 与 KNOWN 白名单
→ `PASS -- every orphan is justified in the SP260 whitelist`。
**门禁互扫陷阱（D-536 复发）**：新门禁 KNOWN 表引用 SP260 白名单宏名 →
SP260 门禁报"10 个全部已被使用"；修法=`all_text()` **双向排除**对方。
**教训**：两个门禁互相引用对方清单时，必须**双向排除**——单向只解决一半。
**自测六用例**：孤儿+已用 FAIL 且点名 / 仅已用 PASS / 文档提及 PASS /
测试使用 PASS / KNOWN PASS 且标 KNOWN / guard PASS。
**变异 5/5 KILLED**：A（禁 src）、B（禁 docs）、C（禁 tests）、
D（忽略 KNOWN）、E（禁 guard 排除）。
报告 `build/SP265-ORPHAN-MACROS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

