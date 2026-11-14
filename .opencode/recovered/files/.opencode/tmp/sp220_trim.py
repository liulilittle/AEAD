import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-407')
end = s.index('## D-409')
new = '''## D-407+D-408 【已压缩】"打印但不计数"的失败；以及"低于地板"是测量告警不是性能不合格
[病例一·打印 rc 不计数] `verify-isa-flags.sh` 的"空 src/"用例打印 `build rc=1` 却给出
    `RESULT: PASS`：构建确实失败（剥掉内部头文件后 tests/pq 必然编译不过），而 rc 只被
    `echo` 出来、从未累加进 FAILURES。判据：出现"echo 一个退出码"必须追问它是否进 FAILURES，
    不进就是装饰；用例范围要写成断言（只断言配置与占位符生成，并声明完整构建超出范围）；
    修完必须变异——改坏占位符要转红，删掉断言要回到能空转的绿。
    副产物：`WORK=/tmp/…` 违反"产物不出 F:\\AEAD"，已改为 `build/verify-isa-flags`。
[病例二·低于地板] `cpb=0.099 floor=0.1300 ratio=0.7621 FAIL(below-floor)`：比理论指令地板
    还快 24%。这不是性能不合格，而是**测量健全性检查**（内核不可能比它必须执行的指令更快
    ⇒ TSC 漂移/没跑到/内核没选中/地板过时）。独立复验 `ours_min=0.1007` 证明测量真、地板偏保守。
    修法：状态名自解释 `FAIL(impossible-fast<0.80x, check measurement/floor)`；地板来源
    必须能追溯到树里**现存**的证据（原引用已删除的文件等于把数字变成传说）；不要因为措辞
    难看就删掉这个分支——那是把测量守卫当误报。
[同族] D-403、D-406b、D-406c、D-341。

'''
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-407+D-408 compressed')

