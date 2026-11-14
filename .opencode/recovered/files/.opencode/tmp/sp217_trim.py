import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-421 ')
end = s.index('## D-430 ', start)
new = (
    '## D-421 【已压缩】先算"就算全拿到了也只有多少"，再决定要不要写那行代码\n'
    '[症状] AES-GCM 对 OpenSSL 1.36x，SP177-SP179 三轮分别归因"重叠不足""CLMUL 吞吐下限"\n'
    '    "归约占 19%"，每条路径实测收益都在 2% 以内或更差。根因是只看单部件占比，没算绝对上界：\n'
    '    把归约（19.2%，且它是 GHASH 的定义不可能去掉）整个去掉也只到 1.015x OpenSSL ⇒\n'
    '    **最理想情况只是打平**，这条研究线从起点就不该走。\n'
    '[判据] ① 动手前先算 `绝对上界 = 当前值 x (1 - 可去除部分)` 并与目标比，不达标就不进该方向；\n'
    '    ② 指令下限也要先算（GHASH 每 512B 需 32 条 VPCLMULQDQ，实测 34 ⇒ 已在下限上）；\n'
    '    ③ 上下界同时夹住即可宣布方向封闭，"部件占比 N%"永远不是开工理由。\n'
    '[同族] D-420（占比≠可回收）、D-419（吞吐下限 vs 重叠不足）。\n\n'
)
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-421 compressed')

