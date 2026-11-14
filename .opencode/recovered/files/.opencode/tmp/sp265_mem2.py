import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-547 两个门禁互相引用对方清单时必须双向排除——单向排除只解决一半
[症状] 新增 `check-doc-orphans.py`，其 `KNOWN` 表列出 SP260 白名单的 10 个宏名；
     而 SP260 的 `check-doc-macro-usage.py` 扫描 `scripts/` →
     **这 10 个宏突然"被使用"**，SP260 报 `FAIL whitelist: ... is now USED`（10 条）。
[根因] 门禁 A 的清单被门禁 B 的扫描范围覆盖，而 B 只排除了自己。
[判据] ① 门禁的"记录/清单/白名单"**不算使用**；
     ② 当门禁 A 引用门禁 B 的清单时，**B 的扫描范围必须排除 A**；
     ③ 判据：两个门禁共享同一份名单时，必须**双向排除**——
     单向排除只解决"自己看自己"，解决不了"对方看自己"。
[实测] `all_text()` 同时排除两个门禁脚本后，SP260 恢复 PASS（10 个仍未使用）。
[同族] D-536（自我引用扫描器）、D-545（块级跳过）。

## D-548 位置不当的公共宏是死重的信号——"未被采用的重构残留"
[症状] `AEAD_ROUND16(n)`/`AEAD_ROUND64(n)` 是函数式宏（向上取整到 16/64），
     却位于 `aead_common.h` 的 "Expanded key material sizes" 小节；
     **全仓库零使用**（取整均内联计算）。
[根因] 重构时引入了通用宏，但调用点从未改用；又被放进语义无关的小节。
[判据] ① 公共宏若在 `src/`、`tests/`、`bench/`、`docs/` **全无出现**，
     它是**死重或未公开的 API 承诺**——必须给理由或删除；
     ② **位置**是第二信号：放在"密钥尺寸"小节的取整宏，说明它不属于那里；
     ③ 判据：删除前确认取整模式是否都是内联（是则宏未被采用）。
[实测] 删除后 build-deliver 零错误、ctest 124/124。
[同族] D-535（未使用是报告）、D-537（白名单要带理由）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **When two gates reference each other's lists, exclude both — a "
    "one-way exclusion only solves half.** The new orphan gate's KNOWN table "
    "lists the ten macros whitelisted by the usage gate, and the usage gate "
    "scans `scripts/`, so all ten suddenly looked \"used\" and it failed with "
    "`FAIL whitelist: ... is now USED`. A record is not a use: each gate's "
    "scan must exclude the scripts that record its own list AND the scripts "
    "that record the other gate's list (SP265, D-547).\n"
    "- **A public macro that appears nowhere else is either dead weight or an "
    "unpublished API promise — and a misplaced section is the tell.** "
    "`AEAD_ROUND16(n)`/`AEAD_ROUND64(n)` rounded up to 16/64 yet sat under "
    "\"Expanded key material sizes\" in `aead_common.h`, and no `src/`, "
    "`tests/`, `bench/` or `docs/` file used them (every rounding site "
    "computes `& ~(size_t)15u` inline). They were an unused refactor "
    "leftover and were deleted; build stayed clean and ctest 124/124 "
    "(SP265, D-548).\n"
)
marker = "- **Skip at the item level"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

