import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-663 修复 gen-kats.py 的 NameError
[排查] `gen-kats.py` 的负控路径（文档缺失时是否 fail-closed）。
[缺陷] `:27` 使用 `ROOT` 但 `:28-29` 才定义 → **NameError，脚本完全无法运行**。
[修复] `HERE`/`ROOT` 定义移到 `DOCS` 之前。
[验证] 修复后 fail-closed（`FATAL: missing source document`）；变异 KILLED；
      `py_compile` OK；18 门禁 PASS。
[判据] 生成器须 fail-closed；定义顺序须在使用之前。
[实测] 修复后脚本可运行并 fail-closed。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`gen-kats.py:27` used `ROOT` before its definition at `:29`, so the '
    'script raised NameError and could never run.** A generator that cannot '
    'run is worse than a missing one: it looks present in the tree. Verify a '
    'generator by running it with its inputs absent and checking the '
    'diagnostic is fail-closed (FATAL), not a Python traceback (SP336, D-663).\n'
)
marker = '- **`vectors_index.md` omitted `kat_camellia.h` '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

