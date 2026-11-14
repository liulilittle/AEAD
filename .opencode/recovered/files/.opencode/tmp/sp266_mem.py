import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP266：函数式宏移位安全——头文件函数式宏 3 个（`AEAD_CCM_MAX_BYTES_FOR_L`、'
    '`AEAD_VERSION_MAKE`、`AEAD_STATIC_ASSERT`），均有文档。'
    '**真实缺陷**：`AEAD_CCM_MAX_BYTES_FOR_L(L)` 公式对 L=2..8 正确（实测匹配 '
    'RFC 3610），但 **L=0 → 移位 64、L=9 → 移位 -8，均为 C 未定义行为**；'
    '实测 gcc -O2 下 **L=9 静默返回 255**（调用方做缓冲区检查会严重低估）。'
    '**修法**：加范围守卫，越界折叠 `UINT64_MAX`（L=2..8 不变）。'
    '**C0**：build-deliver 零错误、ctest **124/124**（`perf_floor_headroom` '
    '再次红是陈旧测量记录，重跑后 PASS）。新增门禁 '
    '`scripts/check-macro-shifts.py`（变量移位必须有范围守卫，先剥移位运算符'
    '再查比较符；常量移位不算）：**PASS**。**两处门禁缺陷**（`>>` 的 `>` '
    '被当成守卫；`SHIFT` 正则只匹配变量移位使过滤成死代码）。'
    '**变异 4/4 KILLED**。build/SP266-MACRO-SHIFT-SAFETY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP266 — 函数式宏移位安全：AEAD_CCM_MAX_BYTES_FOR_L 的未定义行为
**清点**：头文件函数式宏 3 个，均有文档。
**真实缺陷**：`AEAD_CCM_MAX_BYTES_FOR_L(L)` 公式对 L=2..8 **正确**
（实测 65535/16777215/…/2^64-1 全匹配 RFC 3610），但 **L=0 → 移位 64、
L=9 → 移位 -8，均为 C 未定义行为**；实测 gcc -O2 下 **L=9 静默返回 255**
（调用方做缓冲区检查会严重低估）。
**修法**：`include/aead/aead_aead.h:750` 加范围守卫，越界折叠 `UINT64_MAX`
（L=2..8 不变）。实测 L=0/1/9/10 → UINT64_MAX；L=2..8 不变。
**C0**：build-deliver 零错误；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是重建后陈旧测量记录，重跑后 PASS）。
**新门禁** `scripts/check-macro-shifts.py`：解析跨行函数式宏 → 匹配变量移位
→ 要求范围守卫（**先剥 `<<`/`>>` 再查比较符**）→ 常量移位不算
→ `PASS -- every variable shift is range-guarded`。
**两处门禁缺陷**：① `GUARD` 把 `>>` 的 `>` 当成守卫 → 先剥移位运算符；
② `SHIFT` 正则只匹配变量移位 → 常量移位从不进入过滤，过滤成**死代码**，
变异 C SURVIVED → 正则同时匹配常量与变量移位。
**自测五用例**：有守卫 PASS / 无守卫 FAIL 且点名 / 常量移位不报告 /
对象式宏不报告 / 三元守卫 PASS。
**变异 4/4 KILLED**：A（禁守卫检测）、B（移除移位剥离）、
C（常量移位也报告）、D（禁函数式宏识别）。
报告 `build/SP266-MACRO-SHIFT-SAFETY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

