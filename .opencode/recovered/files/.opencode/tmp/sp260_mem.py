import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP260：处置 10 个未使用公共宏——逐一审查上下文与**同 header 兄弟宏使用率**'
    '（80%-100% 被使用），判定**全部是有意的 API 面**（RFC 8439/5869/8446 常量、'
    '上下文对齐、结构体填充），**不删除**。处置：`check-doc-macro-usage.py` 加 '
    '**`WHITELIST`（每条带理由）+ 自检**（条目必须仍存在且仍未使用——'
    '宏消失/获得调用者即 FAIL）。**一个探针缺陷**：脚本扫到自身 WHITELIST '
    '→ 报"10 个全部已被使用"；用 `__file__` 排除自身修正。'
    '**另一处**：有未白名单的宏时措辞仍说 "all whitelisted"——改为区分两种 PASS。'
    '**变异 2/2 KILLED**（禁用自检；移除自身排除）。'
    'build/SP260-UNUSED-MACRO-WHITELIST.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP260 — 处置 10 个未使用公共宏：白名单 + 自检
**逐一审查**：10 个宏都坐在**活跃使用的 API 组**里（兄弟宏使用率
20/25、11/13、15/18、43/44、25/26），且 header 注释说明用途
（RFC 8439/5869/8446 常量、上下文对齐、结构体填充）→ **全部是有意的 API 面**，
不删除。
**处置**：`check-doc-macro-usage.py` 加 `WHITELIST`（每条带理由）+ **自检**：
条目必须仍存在且仍未使用（宏消失 → FAIL；获得调用者 → FAIL）。
结果 `PASS -- 10 unused macro(s), all whitelisted with a reason`。
**自检价值**：白名单是**带到期条件的豁免**——宏被用/消失都必须同步更新。
**探针缺陷**：脚本扫 `scripts/` 时扫到**自身 WHITELIST** → 报"10 个全部已被使用"；
用 `os.path.abspath(__file__)` 排除自身修正。
**教训**：自我引用的扫描器必须排除自己，否则"记录"被当成"使用"。
**措辞修正**：有未白名单的宏时不再说 "all whitelisted"，改为
`N WITHOUT a recorded reason: ...`（仍 PASS 但明确指出）。
**自测**：真树 rc=0；未白名单宏被报告且标 `(no reason recorded)`；
白名单指向不存在的宏 → rc=1；指向已获得调用者的宏 → rc=1。
**变异 2/2 KILLED**：A（禁用自检）；B（移除自身排除 → 真树自检失败）。
报告 `build/SP260-UNUSED-MACRO-WHITELIST.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

