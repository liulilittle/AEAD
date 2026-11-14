import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-509 覆盖门禁的 glob 决定"哪些树存在"，漏一种命名形式就是六棵隐形树
[症状] `check-tree-coverage.sh` 的 glob 是 `build-*` + `build/wsl-*`；
     六棵已配置已执行的树位于 `build/<name>`（async-usability / sp5-tls /
     sp5b-asio / sp5b-asio-off / tls-legacy-fix / tsan），从未被检查。
     扩为 `build-*/` 与 `build/*/` 后立即报 6 GAP。
[根因] glob 是按**命名惯例**写的（`build-<name>` / `build/wsl-<name>`），
     而仓库里还存在第三种惯例 `build/<name>`；门禁的"全集"因此小于实际全集。
[判据] ① 覆盖类门禁的枚举必须**穷举目录**（如 `build-*` 与 `build/*/`），
     不能只列出已知的命名形式；② glob 必须带尾斜杠（`/`），
     否则会匹配同名**文件**；③ 新增命名形式时（如 `build/<name>`）
     必须回头核对既有门禁是否看得见；④ 判据：门禁报告的"测试树总数"
     应与磁盘上"已配置树总数"对账，差值即盲区。
[实测] 扩 glob 后 30 → 36 棵；六棵从"隐形"变为 `OK (documented exclusions: ...)`。
[同族] D-507（完整记录≠完整套件）、D-508（ctest -N 自伤）。

## D-510 排除清单格式必须空格分隔；printf 省略分隔符会拼成一个名字
[症状] 四个门禁的 `write_exclusions()` 用 `printf '%s' $missing` 输出排除名，
     结果拼成 `aead_anyaead_backend_parityaead_ccm...` 一个超长名字；
     门禁按空白切分后只得到一个不存在的名字，排除全部失效。
[根因] `printf '%s'` 不带分隔符，$missing 的换行被命令替换吃掉后逐字相接。
[判据] ① 输出**结构化清单**时必须显式分隔符：`printf '%s ' $list`
     或 `printf '%s\\n' $list` 后转空格；② 消费者按空白切分时，
     生产者必须保证分隔；③ 自测夹具应包含"多名字"情形并断言切分结果
     （此处=门禁的按名字比对断言，直接暴露了该缺陷）。
[实测] 改 `printf '%s ' $missing` 后排除项正确显示为空格分隔的 119 个名字。
[同族] D-503（printf 多参数只写第一行）、D-484（锚点失效）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A coverage gate's glob decides which trees exist — miss one naming convention and six "
    "configured, executed trees become invisible.** `check-tree-coverage.sh` globbed `build-*` and "
    "`build/wsl-*`, but six trees live at `build/<name>` (async-usability, sp5-tls, sp5b-asio, "
    "sp5b-asio-off, tls-legacy-fix, tsan); they had never been checked. Widening to `build-*/` and "
    "`build/*/` surfaced 6 GAPs immediately. Enumerate directories exhaustively, always end the glob "
    "with `/` (otherwise it matches files too), and reconcile the gate's reported tree count against "
    "the number of configured trees on disk — the difference is the blind spot (SP246, D-509).\n"
    "- **An exclusion list must be separated: `printf '%s' $list` concatenates everything into one "
    "name.** The four scoped gates wrote `aead_anyaead_backend_parityaead_ccm...` and the coverage "
    "gate's whitespace split yielded a single nonexistent name, silently voiding every exclusion. "
    "Always emit an explicit separator (`printf '%s ' $list`), and make the selftest assert the "
    "split result — here the gate's own by-name assertions exposed the defect immediately (SP246, "
    "D-510).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

