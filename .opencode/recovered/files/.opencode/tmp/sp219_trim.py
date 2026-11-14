import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()

old_a_end = s.index('## D-406b "默认 OFF"的可选层')
new_a = '''## D-406a 【已压缩】用分隔符解析文件名，含换行/制表符的名字会伪装成"缺失文件"
[症状] 用 `find -printf '%P\\t%T@'` 逐行判工作树冗余，每棵树都报 `absent=2`，
    两个"文件名"竟是 `cn_count])` 与 `s=s.replace(const` —— 那是一个真实文件名里的
    换行被 `read` 拆开。改用 Python `os.walk` 按原始字节处理后幻影消失。
[判据] ① 遍历文件名默认假设名字含换行/制表符/前导空格，用 NUL 分隔或语言级 API；
    ② "缺失文件"的内容像代码片段（带 `(`、`]`、`=`）时先怀疑解析；
    ③ 冗余判定要两条独立判据同时成立（无独有文件 + 无更新文件）。
[同族] D-341。

'''
s = s[:s.index('## D-406a')] + new_a + s[old_a_end:]

old_c_start = s.index('## D-406c 时限断言写成')
old_c_end = s.index('## D-407')
new_c = '''## D-406c 【已压缩】时限断言写成"机器做不到 X"，是测机器不是测库
[症状] `async_timeout` 用 `timeout_ms=1` 要求 2 MB GCM 做不完，而本机只要 0.272 ms
    ⇒ 慢机器过、快机器败，与库行为无关。修法：`timeout_ms=0` 让截止时间已到期，
    确定性触发超时路径（负值=不设时限，不是替代）。变异：`0`→`-1` 必须转红（实测 RED）。
[判据] ① 出现"要在 X 毫秒内做不完/做完"就是速度断言，换成确定性触发或与实测基线绑定；
    ② 时间断言写完必须做"把条件关掉会不会红"的变异。
[同族] D-406b、D-406a。

'''
s = s[:old_c_start] + new_c + s[old_c_end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('trimmed D-406a and D-406c')

