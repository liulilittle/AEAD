import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-454 ')
end = s.index('## D-455 ')
new = '''## D-454 【已压缩】变体筛选先看对象身份：三个不同的标志名可以编译出同一份目标文件
[症状] 给 `sha3_bmi.c` 试五个"变体"，其中 `-frename-registers` 族的三个目标文件 sha256
    完全相同（`81e2e1f2…`）——照旧测下去它们之间的"差异"全是噪声；真正改机器码的只有
    `-funroll-loops`（对象 `81e2e1f2` vs base `871c9eab`，指令 335 vs 351）。实测中位数
    SHA3-256 −6.98%、SHA3-512 −5.99%、SHAKE128 −5.76%、SHAKE256 −4.23%，而三个不经过该文件
    的对照行在 ±1% 内。
[判据] ① 变体先按对象 sha256 去重再谈性能；② 对照行的中位数漂移就是本底，收益须显著大于它；
    ③ 交替顺序每轮交换；④ 结论写"median/best case"，不写"加速比"。
[同族] D-453、SP210、D-442。

'''
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-454 compressed')

