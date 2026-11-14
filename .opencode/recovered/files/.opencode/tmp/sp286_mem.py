import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP286：`check-internal-comments.py` 多行 inline 函数漏检 + 家族体跳过——'
    '`INLINE` 要求 `{` 在签名同一行，且门禁用 `INLINE.match(line)`（**逐行**）'
    '→ **56 个内部 inline 函数**（39 个 `{` 在下一行 + 17 个签名跨行）'
    '**从未被检查**（`total: 20` 而非 `76`）。**修法**：`INLINE` 非贪婪 + '
    '`finditer(text)` + `start_line` 映射。**修复后暴露 21 个真实未覆盖函数**。'
    '**第二处缺陷**：回退只跳过 inline 起始行，不跳过 **inline 函数体**——'
    '家族注释后的第一个函数体阻止后续成员被覆盖（SP271 规则的真实缺陷）。'
    '**修法**：回退新增函数体跳过（`body_extent()` 花括号匹配）+ 空行跳过。'
    '真树 `no covering comment: 0`。补 21 个注释。**变异 3/3 KILLED**。'
    'build/SP286-INTERNAL-COMMENTS-MULTILINE-AND-BODY-SKIP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP286 — check-internal-comments.py 多行 inline 函数漏检与家族体跳过
**排查**：`#` 指令分类无新形式。发现**同型漏检**：`INLINE` 要求 `{` 在签名
**同一行**，且门禁用 `INLINE.match(line)`（**逐行**）→ **56 个内部 inline
函数**（39 个 `{` 在下一行 + 17 个签名跨行）**从未被检查**（`total: 20`
而非 `76`）。
**修法一**：`INLINE` 非贪婪 `[^;{]*?` + `re.M`；门禁改 `finditer(text)`
+ `start_line` 映射。**修复后暴露 21 个真实未覆盖函数**。
**修法二（家族体跳过）**：补注释后仍剩 7 个——回退只跳过 inline 起始行，
不跳过 **inline 函数体**（家族注释后的第一个函数体阻止后续成员被覆盖，
SP271 规则的真实缺陷）。新增 `body_extent()`（花括号匹配）+ 空行跳过。
真树 `no covering comment: 0`、PASS。
**补注释 21 个**（全部真实缺口）：`aead_store_be_partial`、
`aead_arm_zip16/32/64`、`aead_arm_shr128_n`、`aead_atomic_load_u32/store_u32`、
`aead_hdr_init`、`aead_gv_shl128/shr128/powers_init/powers32_init/powers8_init`、
`ldz/stz/sbox1-4`、`seed_s0_of_pre/seed_s1_of_pre`。
**自测五项**：真树 PASS / `{` 下一行带注释 PASS / `{` 下一行无注释 FAIL /
家族体+空行跳过 PASS / `#define` 打断家族 FAIL。
**变异 3/3 KILLED**：A（逐行 `.match()`）/ B（无函数体跳过）/ C（无空行跳过）。
**C0**：改动 8 个源文件（仅注释）；`cmake --build build-deliver -j4` rc=0；
ctest **124/124**（`perf_floor_headroom` 首次红是陈旧测量记录，重跑
`perf-floor-gate.sh` 后 PASS，非回归）；17 个门禁全部 PASS。
报告 `build/SP286-INTERNAL-COMMENTS-MULTILINE-AND-BODY-SKIP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

