import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP294：`check-doc-commands.py` 漏扫 `docs/guide/`——'
    '`documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` → '
    '`docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）'
    '**从未被验证**。**当前无害**（4 个命令都真实），但**结构性缺陷**。'
    '**修法**：改为 `os.walk(docs)` 递归扫描。真树仍 PASS。**变异 1/1 KILLED**。'
    'build/SP294-DOC-COMMANDS-RECURSIVE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP294 — check-doc-commands.py 漏扫 docs/guide/（递归扫描修复）
**排查**：`check-doc-macro-usage.py` 的 `.inc` 后缀未扫描——但 3 个 `.inc`
引用的公共宏**同时**在 `.c` 中出现 → **无缺陷**（0 个"仅 `.inc` 使用"）；
`check-doc-commands.py` **漏扫 `docs/guide/`** → **真实缺陷**。
**缺陷**：`documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` →
`docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）
**从未被验证**。当前无害（4 个命令都真实），但**结构性缺陷**。
**修法**：改为 `os.walk(docs)` 递归扫描全部 `.md`。真树仍 PASS。
**自测三项**：真树 PASS / guide 不存在的脚本 FAIL / guide 真实脚本 PASS。
**变异 1/1 KILLED**：A（只扫顶层 `docs/*.md`）。
**C0**：无 C 代码改动；`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP294-DOC-COMMANDS-RECURSIVE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

