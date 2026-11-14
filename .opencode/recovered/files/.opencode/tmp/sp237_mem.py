import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP237：清空 16 棵 PARTIAL 树——先备份全部 LastTest.log 到 `build/sp237-logs/`，'
        '再逐棵 `ctest -j4 --output-on-failure` 重跑完整套件，**16/16 EXIT=0、'
        '全部 `100% tests passed, 0 tests failed`**；门禁从 `16 partial` 变为 '
        '**`0 gap(s), 0 partial`** / `RESULT: PASS -- every configured tree has been executed in full`。'
        '变异：把 `build-eddsa` 的 LastTest.log 截断成 3 条 → 门禁正确报 `PARTIAL tests=124 recorded=3`，'
        '还原后回 0 partial（证明不是"全 0 才通过"）。build/SP237-PARTIAL-TREES-REEXECUTED.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP237 — 清空 16 棵 PARTIAL 树
SP230 的树覆盖门禁自接入 `build-all.sh` 后长期报 16 棵 PARTIAL（LastTest.log 只剩
1~26 条，因 `ctest -R/-N` 覆盖与工具超时中断，见 D-479）。本轮先备份 16 份
LastTest.log 到 `build/sp237-logs/`，再逐棵 `ctest -j4 --output-on-failure` 重跑
（跨架构树的模拟器已在各自 CMakeCache 的 `CMAKE_CROSSCOMPILING_EMULATOR` 里）。
**结果：16/16 EXIT=0，全部 `100% tests passed, 0 tests failed`**（非零失败 0）：
c0-san 121、aarch64 103、arm32 100、loongarch64 99、mips64 99、ppc64le 100、
riscv64 101、s390x 101、la-lasx-nohw 99、rv-rvv-nocpu 99、rv-sha 101、
rv-zkn-nocpu 99、sha-ppc64le 100、sha-s390x 101、ssl3-aarch64 103、sve2 103。
门禁复跑：**`30 test-bearing tree(s) checked, 0 gap(s), 0 partial` /
`RESULT: PASS -- every configured tree has been executed in full`**。
**变异测试**：把 `build-eddsa` 的 LastTest.log 截断成 3 条（注册 124）→ 门禁正确报
`PARTIAL build-eddsa tests=124 recorded=3`；还原后回 `0 gap(s), 0 partial`。
报告 `build/SP237-PARTIAL-TREES-REEXECUTED.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

