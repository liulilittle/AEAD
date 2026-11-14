import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-666 修复 check-doc-gates.sh 路径拼接脆弱性
[排查] `check-doc-gates.sh:41,43` 的 `"scripts/$g"` 对 `../tests/...` 生成
      `scripts/../tests/...`（含冗余 `..`，依赖 CWD）。
[修复] `GATES` 改为仓库根相对路径；循环直接执行 `"$g"`。
[验证] 21/21 PASS；CWD 无关（`/tmp` 下 rc=0）；`build-all.sh:315` 调用正确。
[判据] 门禁路径须仓库根相对且 CWD 无关；禁止 `scripts/../` 冗余组件。
[实测] 修复后 21/21 PASS；CWD 无关。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`check-doc-gates.sh` now lists every gate as a repo-root-relative '
    'path (`scripts/...`, `tests/oracle/...`) and runs it directly, instead '
    'of prefixing `scripts/` (which produced `scripts/../tests/...` for the '
    'KAT gate).** A path with a redundant `..` component works only when the '
    'CWD is exactly right; root-relative paths are CWD-independent '
    '(SP339, D-666).\n'
)
marker = '- **`check-doc-gates.sh` now runs 21 gates: '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

