import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-515 门禁扩展后白名单键失配，报出"假漂移"——键名必须用相对路径而非 basename
[症状] 一致性门禁扩展到 `docs/` 后立即报 `FAIL api/aead_tls_handshake block 1`，
     但该块是**已白名单**的刻意差异。原因：新代码用 `os.path.basename(D)`
     生成键 `api/aead_tls_handshake`，而白名单写的是 `aead_tls_handshake`。
[根因] 白名单键的**命名空间**在扩展目录时改变，但白名单本身没同步；
     `basename` 在不同目录间会重名（`api` vs 未来的其他目录）。
[判据] ① 门禁的**键**必须用相对 ROOT 的路径（`os.path.relpath(D, ROOT)`），
     禁止用 `basename`——后者在目录扩展时必然失配；
     ② 扩展门禁覆盖范围时，必须**同步审计白名单**的全部键；
     ③ 判据：门禁从 PASS 变 FAIL 时，先核对**键名**是否变化，
     再判断是真漂移还是白名单失效（本例为后者）。
[实测] 改用 `os.path.relpath` 后键为 `docs/api/aead_tls_handshake`，
     白名单同步，门禁恢复 PASS（35 对）。
[同族] D-513（翻译漂移）、D-514（符号核对误报）。

## D-516 "无对照物"的文档不是门禁的漏洞，是门禁的不适用范围
[症状] `docs/` 顶层 4 个文档（PORTABILITY / build / perf-floor-gate /
     performance）无 en/zh 对照，一致性门禁跳过它们——这不是缺陷。
[根因] 把"门禁未覆盖"误当成"门禁有漏洞"。
[判据] ① 门禁只对**存在对照物**的对象生效；无对照物的文档要么补对照，
     要么用**其他判据**检查（如与 README 的构建命令一致性）；
     ② 判据：报告"未覆盖"时必须区分"不适用"与"遗漏"——
     本例 4 个文档是"不适用"，`docs/api` 的 34 对是"已覆盖"。
[实测] 清点：34（api）+ 1（docs/README）+ 4（无对照）+ 1（根 README.md）= 40。
[同族] D-511（嵌套 fixture 不适用）、D-509（glob 盲区）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **When extending a gate's coverage, re-derive every whitelist key.** Adding a "
    "`docs/` directory made the key `api/aead_tls_handshake` (from `basename`) while the "
    "whitelist still said `aead_tls_handshake`, so the gate reported a false drift on an "
    "already-whitelisted block. Use `os.path.relpath(D, ROOT)` for keys — `basename` "
    "collides the moment a second directory is added. When a previously passing gate turns "
    "FAIL, check whether the key format changed before believing the drift (SP249, D-515).\n"
    "- **'Not covered by the gate' must be split into 'not applicable' and 'omitted'.** "
    "Four `docs/*.md` files have no en/zh counterpart, so the pair-consistency gate skips "
    "them — that is not a hole. Either give them a counterpart or check them by a different "
    "criterion (e.g. build commands vs README); never report a non-applicable object as a "
    "gap. Inventory: 34 api pairs + 1 docs/README pair + 4 no-counterpart + 1 root README = 40 "
    "(SP249, D-516).\n"
)
marker = "- **In a translated doc pair, 'inline the code' and 'defer to the header' are two"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

