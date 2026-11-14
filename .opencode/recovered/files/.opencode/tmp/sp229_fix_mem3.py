import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
old = 'build/SP229-DEBUG-BUILD-FIXES.md，D-477。'
new = ('build/SP229-DEBUG-BUILD-FIXES.md，D-477/D-478。**D-478 修正 D-464**：SIGHUP 批处理伪影的根因是'
       '**后台作业未脱离会话**（`nohup &` 不换会话，工具调用拆除会话时发 SIGHUP；失败集合随启动时刻漂移）'
       '——改用 `setsid nohup ... < /dev/null > log 2>&1 &` 后同树同节奏 2.5 分钟 **SIGHUP=0**。')
assert s.count(old) == 1
s = s.replace(old, new, 1)
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
old2 = ('环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行跑反复出现 `SIGHUP` 批处理伪影\n'
        '（与 D-464 同型，每轮失败的集合都不同）；两轮共 16 个不同用例**逐个单独重跑全部 rc=0**\n'
        '（`build/sp229-ssl3-san-individual*.log`）。')
new2 = ('环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行跑反复出现 `SIGHUP`，**每轮失败的集合都不同\n'
        '且集中在运行最开始**（D-478 据此定位）：根因是后台作业未脱离会话，`nohup &` 不换会话，\n'
        '工具调用拆除会话时内核发 SIGHUP；两轮共 15 个不同用例**逐个单独重跑全部 rc=0**\n'
        '（`build/sp229-ssl3-san-individual*.log`）。改用 `setsid nohup ... < /dev/null > log 2>&1 &`\n'
        '后同树同节奏 2.5 分钟 **SIGHUP=0**（`build/sp229-setsid-test.log`）——D-464 的"环境伪影"\n'
        '结论据此修正为**作业编排伪影**。')
assert s2.count(old2) == 1
s2 = s2.replace(old2, new2, 1)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

