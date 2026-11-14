import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-540 空集通过——门禁必须报告 checked 数，0 时禁止当作通过
[症状] `check-doc-structs.py` 初版只扫 `docs/api/`，而 `aead_key` 在
     `docs/PORTABILITY.md`；实跑报 **"0 checked" 且 PASS**——一个结构体都没查，
     门禁却是绿的。
[根因] 门禁的扫描范围小于被检查对象的分布。
[判据] ① 门禁必须**报告 checked 数**；② checked=0 时**禁止 PASS**——
     要么 FAIL（"没有可查对象"是缺陷），要么显式声明"不适用"并给出理由；
     ③ 判据：门禁的 glob/扫描范围必须**覆盖被检查对象的全部已知位置**，
     用清点（"对象分布在哪"）来定扫描范围，而不是凭印象。
[实测] 改 `os.walk(docs)` 递归后 checked=18。
[同族] D-509（glob 盲区）、D-516（不适用 vs 遗漏）、D-536（自我引用）。

## D-541 自测用例必须让每个检查独立触发——滞后一步的夹具会让三个变异全部存活
[症状] `check-doc-structs.py` 的自测里 zh 总是**滞后 en 半步**，
     于是 field/name/asym 三个检查**从不在同一用例里独立触发**——
     变异 A（禁字段比对）/B（禁对称）/C（禁名字存在）**首轮全部 SURVIVED**。
[根因] 夹具状态复用，前一个用例的残留让后续检查不可见。
[判据] ① 每个自测用例必须**断言精确的失败计数**（不是只断言 rc≠0）；
     ② 每个检查必须有**只有它能触发的用例**；
     ③ 判据：变异存活时先看夹具是否让该检查根本没执行。
[实测] 改为每用例断言精确计数（field=2/missing=2/asym=1）后 4/4 KILLED。
[同族] D-522（夹具必须含只有目标路径能发现的输入）、D-524（副本看不到真文件变异）。

## D-542 变异以崩溃"杀死"自测不是有效击杀——崩溃必须与断言失败区分
[症状] 变异 C（禁用名字存在性）让门禁的 `sorted(...)[0]` 在空列表上
     抛 IndexError，自测 rc≠0——**看起来被 KILLED，实为崩溃冒充击杀**。
[根因] 自测只断言 rc≠0，不区分"断言失败"与"崩溃"。
[判据] ① 自测必须断言**期望的失败信号存在**（如计数行、点名行），
     并显式守卫"计数行必须存在"；② 判据：变异后先看输出里有没有
     期望的诊断行，没有就是崩溃，必须修门禁或修自测。
[实测] 加守卫后变异 C 以正确的断言失败被 KILLED。
[同族] D-522（夹具）、D-524（副本）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A gate must report its checked count, and zero must never pass.** "
    "`check-doc-structs.py` scanned only `docs/api/` while `aead_key` lives in "
    "`docs/PORTABILITY.md`, so its first run reported \"0 checked\" and PASS — "
    "not one struct examined. Derive the scan range from an inventory of where "
    "the objects actually live, print the count, and fail (or explicitly claim "
    "\"not applicable\") when it is zero (SP262, D-540).\n"
    "- **Each selftest case must trigger exactly one check, and assert the "
    "failure count — a fixture that lags one step behind lets three mutants "
    "survive.** In the struct gate's selftest the zh file always trailed the "
    "en file, so the field/name/asymmetry checks never fired independently and "
    "mutants disabling each of them all survived. Assert precise counts per "
    "case (field=2, missing=2, asym=1), and when a mutant survives, first "
    "suspect that the fixture never reached the check (SP262, D-541).\n"
    "- **A mutant that crashes the selftest is not killed — a crash is not an "
    "assertion.** Disabling the name-existence check made the gate's "
    "`sorted(...)[0]` raise IndexError on an empty list; rc!=0 looked like a "
    "kill. Assert that the expected diagnostic lines exist (and guard that the "
    "count lines are present) so a crash is distinguishable from a real "
    "failure (SP262, D-542).\n"
)
marker = "- **Inlined doc prototypes must be compared parameter-by-parameter"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

