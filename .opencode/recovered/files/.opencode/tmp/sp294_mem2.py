import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-616 documented_files() 漏扫 docs/guide/（check-doc-commands.py）
[症状] `documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` →
     `docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）
     **从未被验证**。当前无害（4 个命令都真实）。
[根因] `os.listdir` 不递归；`docs/guide/` 子目录被跳过。
[判据] ① `documented_files()` 须递归扫描 `docs/` 全部 `.md`；
     ② 判据：`docs/guide/` 中的命令必须被验证。
[实测] 改为 `os.walk` 后真树仍 PASS（4 个命令都真实）。
[同族] D-615（`dirs` 漏扫 docs/guide/）、D-608（漏扫 examples/）。

## D-617 .inc 后缀未扫描但无实际影响（check-doc-macro-usage.py，已排除）
[症状] `all_text()` 的后缀列表未含 `.inc` → 3 个 `.inc` 引用的公共宏
     理论上被漏检。
[排查] 3 个 `.inc` 引用的公共宏（`AEAD_CPU_AVX512BW`/`AEAD_RC2_RK_WORDS`/
     `AEAD_SEED_ROUNDS`）**同时**在 `.c` 中出现（`.inc` 被 `.c` 包含）→
     **0 个"仅 `.inc` 使用"的宏** → 无实际影响。
[判据] ① 判定漏检是否致害，须比较"仅该后缀使用"的符号数；
     ② 判据：0 个"仅 `.inc` 使用"的宏。
[实测] 0 个 → 不修。
[同族] D-608（漏扫 examples/）、D-616（漏扫 docs/guide/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A non-recursive `os.listdir` over `docs/` silently skips every '
    'subdirectory.** `check-doc-commands.py` missed `docs/guide/` (4 commands) '
    'the same way the pair-consistency gate missed it. Use `os.walk` '
    '(SP294, D-616).\n'
    '- **Before "fixing" a suffix blind spot, count the symbols that ONLY '
    'that suffix uses.** The macro-usage gate does not scan `.inc`, but every '
    'public macro referenced in a `.inc` is also referenced in the including '
    '`.c`, so 0 macros were actually misreported -- no fix needed (SP294, '
    'D-617).\n'
)
marker = '- **A hardcoded scan-directory list silently misses new subdirectories.**'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

