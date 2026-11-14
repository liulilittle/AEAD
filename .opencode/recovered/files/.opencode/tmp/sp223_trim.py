import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()

start = s.index('## D-399 ')
end = s.index('## D-400')
new = '''## D-399 【已压缩】组件成本要在真实调用形状里复核；为"不改"做变异会撞出真缺口
[症状] 注释"fifteen powers cost 171 cycles"看着像可删的浪费；成对测 512 倍数与 +16 B
    （8192→8208、65536→65552）差 **16 cyc** ⇒ 净成本 5-22 周期（0.25%）。171 是**孤立**
    读数，真实调用里它与被覆盖的多级 fold 在乱序窗口内重叠。
[判据] 用组件成本论证改动前必须做**成对长度**端到端 A/B；孤立读数是上界，<1% 时不要为它
    改热路径。**[同轮] 为证明"不改"有安全网而做变异，撞出真缺口**：rung4 的 32 块组步进、
    退出条件、内联尾部此前**零覆盖**（旧测试最长 8193 B 只触发一次组），三变异体全绿；
    补 `x86_ghash_rung4_group_boundaries` 后 M2/M4/M5 转红。
[同族] D-343、D-337、D-335、D-341。

'''
s = s[:start] + new + s[end:]

# D-397/D-398: keep both judgements, drop the narrative.
start = s.index('## D-397 / D-398 ')
end = s.index('## D-399 ')
new2 = '''## D-397+D-398 【已压缩】比值前先对齐时间窗口；新基线必须自带输出校验
[症状①] bench 报短报文慢 2.5-3.5x，同体制实测却快 1.6-2.8x：`setup()/teardown()` 在 TSC
    窗口外，而 OpenSSL 侧是完整的 `EVP_CipherInit_ex` 与 `Final+GET_TAG`（每消息 1190 周期，
    与长度无关），64 B 时只计了参考实现 12% 的工作。
[判据①] 报比值前必须回答**两边计时区各自包含哪些步骤**；一端原子 API、另一端分阶段时必须
    给同体制的第二组数，落地方式是**新增列而非覆盖旧列**。
[症状②] 新基线首版不比较输出 ⇒ 写 `out+1` 的变异全绿；测试又用 `if (both>0) else SKIP`
    守卫 ⇒ 不做 init 的变异也全绿。
[判据②] 新增基线等于新增一个实现，必须单独做字节+tag 校验；`else SKIP` 必须先证明跳过条件
    只能由环境产生，用编译期能力宏决定跳过。
[同族] D-341、D-389、D-393、D-348、D-399。

'''
s = s[:start] + new2 + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('trimmed D-397/398 and D-399')

