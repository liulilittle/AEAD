import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
old = (
    '## D-683 aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查\n'
    '[排查] SP355 未验证项——审查非法输入处理。\n'
    '[结论] 无缺陷——`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '`aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方但\n'
    '无直接测试。\n'
    '[判据] 非法输入须安全返回（FREE）；公开 helper 须有测试覆盖。\n'
    '[实测] 非法输入安全返回；aead_ctx_state 为死代码。\n'
)
new = (
    '## D-683 aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查（已纠正）\n'
    '[排查] SP355 未验证项——审查非法输入处理。\n'
    '[结论] 无缺陷——`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '两者均有测试（`test_core_utils.c:402-409,458-467,487-488`、`test_modes.c:1610`）\n'
    '与调用方（`aead.hpp` 7 处 + `aead_key_sane`）。\n'
    '[判据] 非法输入须安全返回（FREE）；公开 helper 须有测试覆盖。\n'
    '[实测] 非法输入安全返回；两者均有测试与调用方。\n'
    '[纠正] 原结论「aead_ctx_state 死代码」错误——grep 命令拼写失误导致漏报。\n'
)
assert old in s, 'D-683 entry not found'
s = s.replace(old, new, 1)
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md corrected')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
old2 = (
    "- **`aead_ctx_state` is dead code: declared `AEAD_API` in `aead_common.h:456` "
    "but called nowhere.** `aead_ctx_kind_of` is used by `aead.hpp` (7 sites) and "
    "`aead_key_sane` (`aead_core.c:428`) but has no direct test. A public helper "
    "with no caller may be API surface, but an indexed-return helper with no test "
    "leaves its error path unverified (SP356, D-683).\n"
)
new2 = (
    "- **`aead_ctx_state` and `aead_ctx_kind_of` are both tested and called: "
    "`test_core_utils.c:402-409,458-467,487-488`, `test_modes.c:1610`, plus "
    "`aead.hpp` (7 sites) and `aead_key_sane`.** An earlier conclusion that "
    "`aead_ctx_state` was dead code was WRONG, caused by a malformed grep "
    "command. Before declaring any helper dead, re-run the search with a "
    "plain pattern and verify the exit status — a silent grep failure looks "
    "exactly like \"no matches\" (SP356 corrected, D-683).\n"
)
assert old2 in s2, 'memory bullet not found'
s2 = s2.replace(old2, new2, 1)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md corrected')

