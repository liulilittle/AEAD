import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-684 aead_hdr_sane magic/kind 绑定验证 + SP356 结论纠正
[排查] SP356 收尾矛盾——`aead_ctx_state` 是否死代码。
[纠正] SP356 原结论**错误**——`aead_ctx_state` 6 处测试 + `aead_ctx_kind_of`
      6 处测试 + `aead.hpp` 7 处调用；根因 grep 命令拼写失误。
[验证] magic=BASE^kind；`aead_hdr_sane` 用头中 kind 自洽校验；
      `aead_hdr_valid` 用调用方 kind 类型校验；四重检查。
[判据] grep 静默失败须用退出码/输出验证；「无匹配」须二次确认。
[实测] 两者均有测试与调用方；magic 绑定正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A malformed grep command reported \"no matches\" for `aead_ctx_state`, "
    "which was read as \"dead code\" and written into the record; a re-run with "
    "a plain pattern found 6 test call sites.** A silent grep failure (bad "
    "path, quoting, or `2>/dev/null`) is indistinguishable from \"zero "
    "results\". Before declaring any symbol unused, re-run the search, check "
    "the exit status, and grep the test directory explicitly (SP356 corrected, "
    "SP357, D-684).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

