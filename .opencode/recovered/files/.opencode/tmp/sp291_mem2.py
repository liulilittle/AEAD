import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-609 夹具复制部分头文件致白名单误判（SP291 自测缺陷）
[症状] 自测夹具只复制 1 个头文件 → 白名单 10 个宏"未定义"→ FAIL。
[根因] 夹具未复制真树全部头文件，白名单检查依赖全部定义。
[判据] ① 夹具须复制真树全部头文件（或禁用白名单检查）；
     ② 判据：夹具须能独立运行门禁的全部检查。
[实测] 复制全部头文件后自测 PASS。
[同族] D-608（漏扫 examples/）、D-604（探针漏扫）。

## D-610 夹具断言绝对计数致误判（SP291 自测缺陷）
[症状] 夹具只复制头文件、无 src/tests/bench/docs/scripts → 325 个宏
     "未使用" → 第 2 项断言 `0` 失败。
[根因] 夹具的"未使用"基数与真树不同，绝对计数断言不成立。
[判据] ① 断言须针对**目标宏是否出现在报告中**，而非绝对计数；
     ② 判据：`AEAD_TEST_MACRO` 的出现/不出现。
[实测] 改为断言目标宏出现/不出现后自测 PASS。
[同族] D-609（夹具不完整）、D-474（ctest 名与测试名混淆）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A fixture that copies only part of the tree breaks a whitelist '
    'check.** `check-doc-macro-usage.py` validates every whitelisted macro '
    'against the header set; a fixture with one header reports all ten as '
    '"not defined". Copy the full header set (or disable the whitelist '
    'check) (SP291, D-609).\n'
    '- **Assert on the target symbol, not on absolute counts, in a fixture.** '
    'A fixture without src/tests/bench has a different "unused macro" base '
    'than the real tree, so `used nowhere: 0` is wrong; assert that the '
    'specific macro does or does not appear in the report (SP291, D-610).\n'
)
marker = '- **A "used nowhere" scan must include every directory'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

