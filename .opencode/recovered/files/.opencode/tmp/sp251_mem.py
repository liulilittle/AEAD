import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP251：文档参数形式自动断言——新增 `scripts/check-doc-args.py`：'
    '解析每个脚本的 `case "$1"` 派发器（权威），提取 README/`docs/*.md` 中'
    '每条 `bash scripts/<name>.sh <args>`（同一行、剥注释），'
    '逐参数断言被接受；**值标志**（`--compiler`/`--jobs`/`--build-dir`/`--reps`）'
    '消费的下一 token 是值、不作参数检查。'
    '文档 6 种调用形式（`release native`、`release native --compiler clang`、'
    '`release aarch64`、无参 ×2、`--run`）全部接受：'
    '**PASS -- all 8 documented argument(s) accepted**。'
    '**三个探针缺陷**：`case` 正则要求 `esac` 行首（改 `\\s*esac`）、'
    '调用参数跨行抓取（改 `[ \\t]+`）、值标志重复消费（引入 `value_flags`）。'
    '**变异 A 首轮 SURVIVED**：门禁有第二条分支同样消费 token，变异**冗余**；'
    '删除冗余分支 + 强化自测（`--mode fast` 夹具）后 **KILLED**。'
    'build/SP251-DOC-ARG-ASSERTIONS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP251 — 文档参数形式自动断言
**方法**：`scripts/check-doc-args.py` 解析脚本 `case "$1"` 派发器（权威），
提取 README/`docs/*.md` 的 `bash scripts/<name>.sh <args>`（同一行、剥注释），
逐参数断言被接受；值标志（`--compiler`/`--jobs`/`--build-dir`/`--reps`）
消费的下一 token 是值、不作参数检查。
**结果**：文档 6 种调用形式全部接受 → `PASS -- all 8 documented argument(s) accepted`。
**三个探针缺陷**：① `case` 正则要求 `esac` 行首 → 改 `case\\s+"\\$1"\\s+in(.*?)esac`；
② 调用参数跨行抓取（`\\s` 匹配换行）→ 改 `[ \\t]+`；
③ `--compiler clang` 的 `clang` 被当独立参数 → 引入 `value_flags`
（派发器分支 `shift` 且读 `${1`）。
**变异 A 首轮 SURVIVED（关键教训）**：门禁有第二条分支
（`elif a.startswith('--') ... i += 2`）同样消费 token → 变异**冗余**。
删除冗余分支、强化自测（`--mode fast` 夹具）后 **KILLED**
（`real tree must pass`）。**变异存活时先判断变异是否真的改变行为**。
**NOTE**：`check-cxx-matrix.sh` 无派发器（不读 `$@`），文档调用无参，
记 NOTE 不静默跳过。
报告 `build/SP251-DOC-ARG-ASSERTIONS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

