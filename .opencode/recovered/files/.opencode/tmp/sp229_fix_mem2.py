import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
old = 'build/SP229-DEBUG-BUILD-FIXES.md，D-477。'
new = ('build/SP229-DEBUG-BUILD-FIXES.md，D-477。`build-ssl3-san`（Debug+ASAN）另有一项真实超时：'
       '`pq_slhdsa` 900 s 不够（复测 elapsed=901 s），已在 `tests/pq/CMakeLists.txt` 对 '
       '`AEAD_SANITIZE AND CMAKE_BUILD_TYPE STREQUAL "Debug"` 把预算提到 3600 s，'
       'Release+san 仍 900 s（重配后 `build-ssl3-san`=3600、`build-c0-san`=900）。')
assert s.count(old) == 1
s = s.replace(old, new, 1)
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
old2 = ('环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行 124 项中 9 项 `SIGHUP`\n'
        '（与 D-464 同型），单独重跑取证中。')
new2 = ('环境伪影：`build-ssl3-san`（原生 Debug+ASAN）并行跑反复出现 `SIGHUP` 批处理伪影\n'
        '（与 D-464 同型，每轮失败的集合都不同）；两轮共 16 个不同用例**逐个单独重跑全部 rc=0**\n'
        '（`build/sp229-ssl3-san-individual*.log`）。另有一项真实超时：`pq_slhdsa`\n'
        '***Timeout 900.11 s***（复测 elapsed=901 s）——注释里的 ~426 s 是 Release 实测，\n'
        'Debug+ASAN 远超 900 s。修法：`tests/pq/CMakeLists.txt` 仅在\n'
        '`AEAD_SANITIZE AND CMAKE_BUILD_TYPE STREQUAL "Debug"` 时把预算提到 3600 s，\n'
        'Release+san 保持 900 s（重配后 `build-ssl3-san`=3600、`build-c0-san`=900）。')
assert s2.count(old2) == 1
s2 = s2.replace(old2, new2, 1)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

