import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP284：`check-doc-api-comments.py` 多行声明支持（重设计完成）——'
    '`DECL` 加 `re.M` + `finditer(text)` → `decl_total: 160 → 543`；'
    '`decl_lines` 集合记录声明全部行（含续行）整体跳过；回退扩展'
    '（空行不打断、`#define` 紧邻注释延续、`typedef`/`struct` 跳过）；'
    'Pass 1 新增多行 detached 检测。**真树 `undocumented: 0`**——'
    'SP283 的 31 个"未文档化"是**原门禁单行匹配的误报**（续行被误判）。'
    '**修文档**：`aead_kdf.h` 删除 450 空行（真实 detached）。'
    '**变异 3/3 KILLED**。build/SP284-API-COMMENTS-MULTILINE-REDESIGN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP284 — check-doc-api-comments.py 多行声明支持（重设计完成）
**修法**：① `DECL` 加 `re.M` + `finditer(text)` → `decl_total: 160 → 543`；
② `decl_lines` 集合记录声明全部行（含续行）整体跳过；③ 回退扩展
（空行不打断、`#define` 紧邻注释延续、`typedef`/`struct` 跳过）；
④ Pass 1 新增多行 detached 检测。
**真树**：`detached: 0`、`no header comment: 0`、`undocumented: 0`、PASS。
**SP283 的 31 个"未文档化"是原门禁单行匹配的误报**（多行声明的续行被
误判为"非声明"）——新版正确识别后消失。
**修文档**：`aead_kdf.h` 删除 450 空行（444-449 注释块与 451 声明间的
空行——新版正确检测为真实 detached）。
**自测五项**：真树 PASS / 多行声明被覆盖 / 无注释 FAIL / 家族 3 个多行
声明 PASS / 多行 detached FAIL。
**一处自测缺陷**：初版第 5 项（多行 detached）PASS——Pass 1 用
`DECL.match(lines[k])`（单行）漏检多行声明。新增多行 detached 检测后 KILLED。
**变异 3/3 KILLED**：A（多行不匹配）/ B（多行 detached 禁用）/
C（家族链回退禁用）。
**C0**：改动头文件 `aead_kdf.h`（删空行）；17 个门禁全部 PASS。
报告 `build/SP284-API-COMMENTS-MULTILINE-REDESIGN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

