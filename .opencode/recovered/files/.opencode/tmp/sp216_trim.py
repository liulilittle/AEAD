import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-402 ')
end = s.index('## D-403 ', start)
new = (
    '## D-402 【已压缩，判据并入 D-412】串行模式比 cpb 必须先除以同形状参考\n'
    '[症状] SM4-CCM 19.96 cpb 精确等于单块加速路径 20.31（portable 43.9），CBC-MAC 数据依赖\n'
    '    使批量无效（批量 0.62 vs 串行 17.9）。同形状参考 AES-CBC 22.3 cyc/块 vs 我方\n'
    '    SM4-CBC 307.1 ⇒ 13.8 倍差距全部来自密码本身；SM4 单轮依赖链 11.57 cyc x 32 =\n'
    '    23.14 cpb 是地板，现有 274 cyc = 17.2 cpb 已在地板之下。\n'
    '[判据] 串行 cpb 只能除以同形状参考；`ratio_soft` 高不代表加速差；"预加载轮密钥"这类\n'
    '    显然的优化也要先实测（309 > 274）。\n'
    '[同族] D-412+D-415、D-341、D-399。\n\n'
)
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-402 compressed')

