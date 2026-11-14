import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-571 空集 + 真值检查 = 静默跳过（check-doc-commands.py --target）
[症状] `known_targets()` 在 `build/wsl-release-native/build.ninja` 不存在时
     返回**空集**；调用方 `if targets and tg not in targets` 的真值检查
     使条件恒假 → `--target` 检查被**静默跳过**（rc=0）。
     探针：无树 → rc=0 PASS；有树 target 缺失 → rc=1 FAIL。
[根因] "没有树"与"没有文档 target"不可区分——空集同时表示两者。
[判据] ① 探测函数必须区分"未配置"与"空结果"（返回 `(names, found)`）；
     ② 未配置时**FAIL** 并点名缺失的资源，禁止静默跳过；
     ③ 判据：无树夹具必须 FAIL。
[实测] 修法后无树夹具 rc=1，真树仍 PASS。
[同族] D-540（空集通过）、D-565（扫描范围错报 0）、D-568（夹具形同虚设）。

## D-572 自测断言消息前缀会让"消息内容变异"存活
[症状] SP274 自测初版断言 `not checked: build tree` 前缀 →
     变异 B（消息去掉具体树名 `build/wsl-release-native`）**SURVIVED**。
[根因] 断言只匹配前缀，未匹配**完整资源名**。
[判据] ① 错误消息断言必须包含**完整资源标识**（路径/名称），不能只匹配前缀；
     ② 判据：消息内容变异必须被 KILL。
[实测] 收紧为完整路径后变异 B **KILLED**。
[同族] D-566（自测只打印不判退出码）、D-569（失败传播无覆盖）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **An empty result set plus a truthiness check silently skips the '
    'check: a probe must distinguish "not configured" from "empty".** '
    '`known_targets()` returned an empty set both when the build tree was '
    'absent and when no targets were documented, and `if targets and ...` '
    'made the `--target` check vanish. Return `(names, found)` and FAIL when '
    '`found` is False, naming the missing resource (SP274, D-571).\n'
    '- **Assert the full resource identifier in an error message, not just a '
    'prefix.** SP274\'s selftest matched `not checked: build tree`, so a '
    'mutant that dropped the specific tree name survived. Matching the '
    'complete path (`build/wsl-release-native is not configured`) kills it '
    '(SP274, D-572).\n'
)
marker = "- **A gate script that keeps"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

