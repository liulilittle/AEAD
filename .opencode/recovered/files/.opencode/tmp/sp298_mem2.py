import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-623 参数捕获含尾随引号致误判（check-doc-args.py）
[症状] `documented_invocations()` 的参数捕获 `[^\\s#`]+` **包含尾随引号**
     （如 `--clean'`）→ 单引号 shell 字符串中的命令（`wsl -e bash -lc '... '
     ./scripts/x.sh ...'`）被误判为参数被拒绝。
[根因] 参数分割未剥离首尾引号。
[判据] ① 参数须 `strip('\\\'"')`；
     ② 判据：`--clean'` 不得被当作参数值。
[实测] 剥离后 `--clean` 被正确接受。
[同族] D-611（Usage 续行漏检）、D-602（注释 part 回附）。

## D-624 documented_files() 漏扫 docs/build/ 与 docs/guide/（check-doc-args.py）
[症状] `documented_files()` 只扫 `README.md` 与 `docs/*.md` →
     `docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）**从未被验证**。
[根因] `os.listdir` 不递归；子目录被跳过。
[判据] ① 须递归扫描 `docs/` 全部 `.md`；
     ② 判据：`docs/build/` 与 `docs/guide/` 中的命令必须被验证。
[实测] 改为 `os.walk` 后 `93 → 102` 个参数、`4 → 8` 个脚本。
[同族] D-616（漏扫 docs/guide/）、D-615（漏扫 docs/guide/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **An argument tokenizer that keeps the closing shell quote '
    'misjudges a documented command.** `wsl -e bash -lc \'... ./scripts/x.sh '
    '--clean\'` yields `--clean\'`, which no dispatcher accepts. Strip `\'"` '
    'from each token (SP298, D-623).\n'
    '- **The same non-recursive `os.listdir` blind spot hit '
    '`check-doc-args.py`: `docs/build/` and `docs/guide/` were never '
    'scanned.** 9 documented invocations were unverified. Use `os.walk` over '
    '`docs/` (SP298, D-624).\n'
)
marker = '- **A non-recursive `os.listdir` over `docs/` silently skips every'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

