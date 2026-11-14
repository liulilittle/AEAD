import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP252：值合法性断言 + `--jobs` 快速失败——**发现 `--jobs` 的值从不校验**：'
    '`docs/build.md:48` 描述 `--jobs N` 为 "parallel build width"，'
    '但脚本把 `JOBS` 原样传给 `cmake --parallel`，'
    '`--jobs notanumber` 先完整 configure 再在 cmake 内部失败（错误不提 `--jobs`）。'
    '**修法**：`scripts/build-wsl.sh:65-72` 加快速失败守卫（非数字/0 → rc=2 点名 `--jobs`）。'
    '新增 `scripts/check-doc-values.py`：解析值变量的第二个 `case`（枚举）或数值守卫，'
    '检查文档中 `--flag value` 与 `--flag=value` 两种形式。'
    '**两个探针缺陷**：内联形式漏检（先 `split(\'=\')` 再查表）、'
    '自测断言误匹配错误信息里的合法值列表（改查 FAIL 行数）。'
    '**变异 B 首轮 SURVIVED**：夹具内联值是合法的 `gcc`，改为非法 `bogus` 后 KILLED。'
    'build/SP252-DOC-VALUE-VALIDATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP252 — 值合法性断言 + `--jobs` 快速失败
**发现**：`--jobs` 的值从不校验——`docs/build.md:48` 描述 `--jobs N` 为
"parallel build width"，但脚本把 `JOBS` 原样传给 `cmake --parallel`；
`--jobs notanumber` 先完整 configure（0.9s + 生成）再在 cmake 内部失败，
错误信息是 cmake usage，**不提 `--jobs`**。
**修法**：`scripts/build-wsl.sh:65-72` 快速失败守卫（非数字/0 → rc=2 点名 flag）；
实测 `--jobs notanumber` rc=2、`--jobs 0` rc=2、`--jobs 16` 正常。
**门禁**：`scripts/check-doc-values.py`——复用 SP251 的"哪些标志消费值"判定，
解析第二个 `case "$VAR"`（枚举）或数值守卫，检查 `--flag value` 与
`--flag=value`。结果 `PASS -- all 1 documented value(s) legal`（当前仅
`--compiler clang`）。
**两个探针缺陷**：① 内联形式漏检（`a in validators` 用整 token 查表，
`--compiler=bogus` ≠ `--compiler`）→ 先 `split('=',1)[0]`；
② 自测断言 `'clang' not in out` 误匹配错误信息里的合法值列表
→ 改查 FAIL 行数。
**变异 B 首轮 SURVIVED**：夹具内联值是**合法** `gcc`，跳过内联检查无失败；
改夹具为**非法** `bogus` 后 **KILLED**（同 SP251 变异 A 的教训：
夹具必须含"只有目标路径才能发现"的输入）。
报告 `build/SP252-DOC-VALUE-VALIDATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

